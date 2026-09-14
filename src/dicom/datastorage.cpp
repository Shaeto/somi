/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://gnu.org>.
 */

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <somi/logfactory.h>
#include <somi/utils/fsutils.h>
#include <somi/utils/strutil.h>
#include <somi/utils/encode.h>
#include <somi/dicom/datastorage.h>
#include <somi/dicom/named_locker.h>
#include <somi/crypto/digest.h>
#include <somi/crypto/hmac.h>
#include <curl/curl.h>
#include <curl/system.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/dicom/error.h>
#include <somi/net/address.h>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <tuple>
#include <shared_mutex>
#include <ctime>
#include <exception>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>

static SomiNamedLocker s_named_locker;

// deDataStorage implementation
const std::string SomiFileSystemStorage::STORAGE_MARKER_FILE = "somi_storage_marker";

SomiDataStorage::SomiDataStorage(const SomiLogger& logger, const std::string& workPath)
: SomiLogger(logger)
, m_workPath(workPath)
{
    // empty
}

std::string SomiDataStorage::normalizePath(std::string path)
{
    if (path.empty() || path[0] != '/')
    {
        path.insert(0, 1, '/');  // add leading slash
    }
    if (path.size() > 1 && path.substr(path.size() - 1, 1) == "/")  // remove trailing slash
    {
        path.erase(path.size() - 1, 1);
    }
    return path;
}

void SomiDataStorage::log(enum_somiLogLevel level, const char* file, int line, const char* msg)
{
    class__LOG(level, file, line, msg);
}

// SomiAbstractFileSystemStorage implementation

SomiAbstractFileSystemStorage::SomiAbstractFileSystemStorage(const SomiLogger& logger, const std::string& workPath)
: SomiDataStorage(logger, workPath)
, m_bytes_received(0)
, m_bytes_sent(0)
{
}

bool SomiAbstractFileSystemStorage::isOpen()
{
    return m_fstream.is_open();
}

OFCondition SomiAbstractFileSystemStorage::write(size_t file_offset, const uint8_t* data, size_t size)
{
    if (!m_fstream.is_open())
    {
        return EC_FileIsNotOpened;
    }

    m_fstream.seekp(static_cast<ssize_t>(file_offset), std::ios::beg);
    if (m_fstream.fail())
    {
        return EC_CantSeek;
    }

    m_fstream.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
    if (m_fstream.fail())
    {
        return EC_CantWriteToFile;
    }
    updateStat(0, size);
    return EC_Normal;
}

OFCondition SomiAbstractFileSystemStorage::read(size_t file_offset, uint8_t* data, size_t& size)
{
    if (!m_fstream.is_open())
    {
        size = 0;
        return EC_FileIsNotOpened;
    }

    m_fstream.seekg(static_cast<ssize_t>(file_offset), std::ios::beg);
    if (m_fstream.fail())
    {
        size = 0;
        return EC_CantSeek;
    }

    m_fstream.read(reinterpret_cast<char*>(data), static_cast<std::streamsize>(size));
    size_t n_read = static_cast<size_t>(m_fstream.gcount());
    updateStat(n_read, 0);
    if (n_read != size)
    {
        size = n_read;
        if (m_fstream.eof())
        {
            return EC_EOF;
        }
        return EC_CantReadFromFile;
    }
    return EC_Normal;
}

bool SomiAbstractFileSystemStorage::getPeerStatistics(uint64_t* bytes_received, uint64_t* bytes_sent)
{
    std::shared_lock<std::shared_mutex> r_lock(m_stat_mutex);
    if (bytes_received != nullptr)
    {
        *bytes_received = m_bytes_received;
    }

    if (bytes_sent != nullptr)
    {
        *bytes_sent = m_bytes_sent;
    }

    return true;
}

OFCondition SomiAbstractFileSystemStorage::getOpenedFileSize(uint64_t& size)
{
    size = 0;
    if (m_fstream.is_open())  // file has been opened earlier
    {
        auto current = m_fstream.tellg();
        if (m_fstream.fail())
        {
            return EC_CantStat;
        }

        m_fstream.seekg(0, std::ios::end);
        if (m_fstream.fail())
        {
            return EC_CantSeek;
        }

        size = static_cast<size_t>(m_fstream.tellg());
        if (m_fstream.fail())
        {
            return EC_CantStat;
        }
        m_fstream.seekg(current, std::ios::beg);
        if (m_fstream.fail())
        {
            return EC_CantSeek;
        }
        return EC_Normal;
    }
    return EC_FileIsNotOpened;
}

void SomiAbstractFileSystemStorage::updateStat(size_t g_count, size_t p_count)
{
    std::unique_lock<std::shared_mutex> wr_lock(m_stat_mutex);
    m_bytes_received += g_count;
    m_bytes_sent += p_count;
}

// SomiFileSystemStorage implementation

std::unique_ptr<SomiDataStorage> SomiFileSystemStorage::createInstance(const SomiLogger& logger, const std::string& workPath)
{
    return std::make_unique<SomiFileSystemStorage>(logger, workPath);
}

SomiFileSystemStorage::~SomiFileSystemStorage()
{
    SomiFileSystemStorage::close();
}

OFCondition SomiFileSystemStorage::check(const somi::net::Address& url)
{
    if (url.scheme().typeof() != somi::net::Scheme::Type::file)
    {
        _somiVLOG_ERR("SomiFileSystemStorage::check: unsupported scheme: [%s]", url.toString().c_str());
        return EC_UnsupportedScheme;
    }

    m_storage_path = extractPathPart(url);
    auto cond = isPathOnMountedFileSystem();
    if (cond.bad())
    {
        _somiVLOG_ERR("SomiFileSystemStorage::check: [%s], [%s]", m_storage_path.c_str(), cond.text());
        return cond;
    }

    return EC_Normal;
}

const std::string SomiFileSystemStorage::getStoragePath() const
{
    return m_storage_path;
}

OFCondition SomiFileSystemStorage::open(const std::string& path, const std::string& file_name, Mode mode)
{
    m_full_fs_path = getFullFSPath(path, file_name);
    auto cond = s_named_locker.lock(m_full_fs_path);
    if (cond.bad())
    {
        _somiVLOG_ERR("SomiFileSystemStorage::open: can't lock [%s], [%s]", m_full_fs_path.c_str(), cond.text());
        return cond;
    }
    cond = openFile(mode);
    if (cond.bad())
    {
        s_named_locker.unlock(m_full_fs_path);
        _somiVLOG_ERR("SomiFileSystemStorage::open: can't open [%s], [%s]", m_full_fs_path.c_str(), cond.text());
    }
    return cond;
}

OFCondition SomiFileSystemStorage::size(uint64_t& size)
{
    auto cond = getOpenedFileSize(size);
    if (cond != EC_FileIsNotOpened)  // file has been opened earlier
    {
        return cond;
    }
    // file is not opened
    if (!somi::fsutil::pathExists(m_full_fs_path, 1 /* file*/))
    {
        // file does not exist
        return EC_FileNotFound;
    }
#ifdef _MSC_VER
    struct _stat st;
    if (::_stat(full_path.c_str(), &st) != 0)
#else
    struct stat st;
    if (::stat(m_full_fs_path.c_str(), &st) != 0)
#endif
    {
        return EC_CantStat;
    }
    size = static_cast<uint64_t>(st.st_size);  // st_size should not be negative but its type is off_t (signed)
    return EC_Normal;
}

OFCondition SomiFileSystemStorage::exists(const std::string& path, const std::string& file_name)
{
    if (somi::fsutil::pathExists(getFullFSPath(path, file_name), 1 /* file*/))
    {
        return EC_Normal;
    }
    return EC_FileNotFound;
}

OFCondition SomiFileSystemStorage::close()
{
    if (m_fstream.is_open())
    {
        _somiLOG_DEBUG("SomiFileSystemStorage::close()");
        m_fstream.close();
        auto cond = s_named_locker.unlock(m_full_fs_path);
        if (cond.bad())
        {
            _somiVLOG_ERR("SomiFileSystemStorage::close: can't unlock [%s], [%s]", m_full_fs_path.c_str(), cond.text());
        }
        m_full_fs_path.clear();
        return cond;
    }
    else
    {
        return m_full_fs_path.empty() ? EC_Normal : EC_FileIsNotOpened;
    }
}

std::string SomiFileSystemStorage::extractPathPart(const somi::net::Address& url)
{
    auto path = normalizePath(url.path().toString());
#ifdef _WIN32
    // conversion /c:/WINDOWS --> c:/WINDOWS if required
    if (path.size() > 2 && path[0] == '/' && path[2] == ':')
    {
        path.erase(0, 1);
    }
#endif
    return path;
}

OFCondition SomiFileSystemStorage::isPathOnMountedFileSystem()
{
    if (!somi::fsutil::pathExists(m_storage_path, 2 /* only dir */))
    {
        _somiVLOG_ERR("SomiFileSystemStorage::isPathOnMountedFileSystem: [%s] does not exist", m_storage_path.c_str());
        return EC_DirectoryDoesNotExist;
    }
    auto marker_path = getFullFSPath("", STORAGE_MARKER_FILE);
    if (!somi::fsutil::pathExists(marker_path, 1 /* only file */))
    {
        _somiVLOG_ERR("SomiFileSystemStorage::isPathOnMountedFileSystem: marker [%s] not found", marker_path.c_str());
        return EC_DirectoryIsNotOnMountedFileSystem;
    }
    return EC_Normal;
}

OFCondition SomiFileSystemStorage::openFile(Mode mode)
{
    const bool rw = (mode == Mode::Write || mode == Mode::Truncate);
    // create directory if required and not exists
    if (rw)
    {
        auto sep_index = m_full_fs_path.rfind(std::filesystem::path::preferred_separator);
        if (sep_index != std::string::npos && !makeDirectory(m_full_fs_path.substr(0, sep_index)))
        {
            _somiVLOG_ERR(
                "SomiFileSystemStorage::openFile: can't create directory [%s]", m_full_fs_path.substr(0, sep_index).c_str());
            return EC_CantCreateDirectory;
        }
    }
    if (mode == Mode::Read && !somi::fsutil::pathExists(m_full_fs_path, 1 /* only file */))
    {
        _somiVLOG_ERR("SomiFileSystemStorage::openFile: file [%s] does not exist", m_full_fs_path.c_str());
        return EC_FileNotFound;
    }
    if (rw && !somi::fsutil::pathExists(m_full_fs_path, 1 /* only file */))
    {
        m_fstream.open(m_full_fs_path, std::ios::in | std::ios::out | std::ios::trunc | std::ios::binary);
    }
    else
    {
        auto open_mode = std::ios::in | std::ios::binary;
        switch (mode)
        {
            case Mode::Write:
                open_mode |= std::ios::out;
                break;
            case Mode::Truncate:
                open_mode |= (std::ios::out | std::ios::trunc);
                break;
            default:
                break;
        }

        m_fstream.open(m_full_fs_path, open_mode);
    }
    if (!m_fstream.is_open())
    {
        _somiVLOG_ERR("SomiFileSystemStorage::openFile: can't open file [%s]", m_full_fs_path.c_str());
        return rw ? EC_CantOpenFileForRW : EC_CantOpenFileForR;
    }
    return EC_Normal;
}

bool SomiFileSystemStorage::makeDirectory(std::string dir)
{
    if (dir.empty())
    {
        return true;
    }

    if (dir.back() != std::filesystem::path::preferred_separator)
    {
        dir.append(1, std::filesystem::path::preferred_separator);
    }

    return somi::fsutil::makeDirectory(dir);
}

std::string SomiFileSystemStorage::getFullFSPath(const std::string& local_path, const std::string& file_name)
{
    std::string full_path;
    full_path.reserve(m_storage_path.length() + 1 + file_name.length());
    full_path.append(m_storage_path);
    if (!local_path.empty())
    {
        full_path.append(1, '/');  // use url path separator here
        full_path.append(local_path);
    }
    full_path.append(1, '/');  // use url path separator here
    full_path.append(file_name);
#ifdef _WIN32
    /* conversion c:/WINDOWS/ --> c:\WINDOWS\ */
    std::replace(full_path.begin(), full_path.end(), '/', std::filesystem::path::preferred_separator);
#endif
    // remove double separators
    std::string::iterator new_end = std::unique(full_path.begin(),
        full_path.end(),
        [](char lhs, char rhs)
        {
            return lhs == rhs && lhs == std::filesystem::path::preferred_separator;
        });
    full_path.erase(new_end, full_path.end());
    return full_path;
}

// SomiS3Storage implementation
std::unique_ptr<SomiDataStorage> SomiS3Storage::createInstance(const SomiLogger& logger,
    const std::string& workPath,
    const std::string& access_key_id,
    const std::string& secret_access_key,
    const std::string& session_token)
{
    return std::make_unique<SomiS3Storage>(logger, workPath, access_key_id, secret_access_key, session_token);
}

SomiS3Storage::~SomiS3Storage()
{
    SomiS3Storage::close();
}

// Timeouts for CURL operations
const long SomiS3Storage::CONNECT_TIMEOUT_SECONDS = 30;
const long SomiS3Storage::TRANSFER_TIMEOUT_SECONDS = 3600;

OFCondition SomiS3Storage::check(const somi::net::Address& url)
{
    _somiVLOG_DEBUG("SomiS3Storage::check: url: [%s]", url.toString().c_str());
    if (url.scheme().typeof() != somi::net::Scheme::Type::aws_s3 && url.scheme().typeof() != somi::net::Scheme::Type::s3)
    {
        _somiVLOG_ERR("SomiS3Storage::check: unsupported scheme: [%s]", url.toString().c_str());
        return EC_UnsupportedScheme;
    }

    m_url = url;
    _somiVLOG_DEBUG("SomiS3Storage::check: m_url: [%s]", m_url.toString().c_str());

    auto normalized_path = normalizePath(url.path().toString());
    if (normalized_path.empty())
    {
        _somiLOG_ERR("SomiS3Storage::check: empty normalized_path");
        return EC_IllegalParameter;
    }

    if (url.scheme().typeof() == somi::net::Scheme::Type::aws_s3)
    {
        // aws_s3
        if (normalized_path.length() < 4)  // "/A/B"
        {
            _somiVLOG_ERR("SomiS3Storage::check: incorrect normalized_path: [%s]", normalized_path.c_str());
            return EC_IllegalParameter;
        }

        _somiVLOG_DEBUG("SomiS3Storage::check: normalized_path: [%s]", normalized_path.c_str());

        auto sep_region_end_index = normalized_path.find('/', 1);
        if (sep_region_end_index == std::string::npos)
        {
            _somiVLOG_ERR(
                "SomiS3Storage::check: can't find region separator in normalized_path: [%s]", normalized_path.c_str());
            return EC_IllegalParameter;
        }

        auto sep_bucket_end_index = normalized_path.find('/', sep_region_end_index + 1);
        if (sep_bucket_end_index == std::string::npos)
        {
            _somiVLOG_ERR(
                "SomiS3Storage::check: can't find bucket separator in normalized_path: [%s]", normalized_path.c_str());
            return EC_IllegalParameter;
        }

        m_region = normalized_path.substr(1, sep_region_end_index - 1);
        _somiVLOG_DEBUG("SomiS3Storage::check: m_region: [%s]", m_region.c_str());

        m_bucket = normalized_path.substr(sep_region_end_index + 1, sep_bucket_end_index - sep_region_end_index - 1);
        _somiVLOG_DEBUG("SomiS3Storage::check: m_bucket: [%s]", m_bucket.c_str());

        m_storage_path = normalized_path.substr(sep_bucket_end_index);
        _somiVLOG_DEBUG("SomiS3Storage::check: m_storage_path: [%s]", m_storage_path.c_str());
    }
    else
    {
        // s3
        m_region.clear();
        m_bucket = m_url.host().toString().substr(0, m_url.host().toString().find('.'));
        m_storage_path = normalized_path;
    }
    std::unordered_map<std::string, std::string> headers;
    auto s3_storage_path = m_storage_path + "/";
    auto res = getHeadersOnly(s3_storage_path, headers);
    if (res.bad())
    {
        _somiVLOG_ERR("SomiS3Storage::check: can't get headers for [%s], [%s]", s3_storage_path.c_str(), res.text());
        return res;
    }
    auto it_cont_len = headers.find("Content-Length");
    if (it_cont_len == headers.end())
    {
        _somiVLOG_ERR("SomiS3Storage::check: can't find Content-Length header for [%s]", s3_storage_path.c_str());
        return EC_AWSError;
    }

    // content length must be 0 for directory
    if (it_cont_len->second != "0")
    {
        _somiVLOG_ERR("SomiS3Storage::check: Content-Length is not 0 for [%s]", s3_storage_path.c_str());
        return EC_AWSError;
    }

    return EC_Normal;
}

const std::string SomiS3Storage::getStoragePath() const
{
    return m_region + "/" + m_bucket + m_storage_path;
}

OFCondition SomiS3Storage::open(const std::string& path, const std::string& file_name, Mode mode)
{
    m_full_path = getFullPath(path, file_name);
    auto cond = lock();
    if (cond.bad())
    {
        _somiVLOG_ERR("SomiS3Storage::open: can't lock [%s], [%s]", m_full_path.c_str(), cond.text());
        return cond;
    }

    cond = createOpenedTemporaryFile();
    if (cond.bad())
    {
        return cond;
    }

    if (mode != Mode::Truncate)
    {
        // read from S3 (if file exists)
        auto read_res = readFromS3();
        if (read_res.bad())
        {
            if (read_res == EC_FileNotFound)
            {
                // file does not exist in S3 but now the temporary file contains response from S3 like "File not found",
                // so we need to remove the temporary and create a new one.
                m_fstream.close();
                ::unlink(m_tmp_file_name.c_str());
                return createOpenedTemporaryFile();
            }
            else
            {
                m_fstream.close();
                unlock();
                _somiVLOG_ERR("SomiS3Storage::open: can't read from S3 [%s], [%s]", m_full_path.c_str(), read_res.text());
                return read_res;
            }
        }
        else
        {
            m_fstream.seekp(0);
            m_fstream.seekg(0);
        }
    }
    return EC_Normal;
}

OFCondition SomiS3Storage::size(uint64_t& size)
{
    auto cond = getOpenedFileSize(size);
    if (cond != EC_FileIsNotOpened)  // file has been opened earlier
    {
        return cond;
    }
    // file is not opened
    return sizeInS3(size);
}

OFCondition SomiS3Storage::exists(const std::string& path, const std::string& file_name)
{
    std::unordered_map<std::string, std::string> headers;
    auto cond = getHeadersOnly(getFullPath(path, file_name), headers);
    if (cond.bad())
    {
        if (cond != EC_FileNotFound)
        {
            _somiVLOG_ERR("SomiS3Storage::exists: error  [%s], [%s]", getFullPath(path, file_name).c_str(), cond.text());
        }
        else
        {
            _somiVLOG_DEBUG("SomiS3Storage::exists: remote file not found [%s]", getFullPath(path, file_name).c_str());
        }
    }
    return cond;
}

OFCondition SomiS3Storage::close()
{
    if (m_fstream.is_open())
    {
        _somiLOG_DEBUG("SomiS3Storage::close()");
        auto cond = writeToS3();
        if (cond.bad())
        {
            _somiVLOG_ERR("SomiS3Storage::close: can't write to AWS S3 [%s], [%s]", m_full_path.c_str(), cond.text());
        }
        m_fstream.close();
        ::unlink(m_tmp_file_name.c_str());
        unlock();
        m_tmp_file_name.clear();
        return cond;
    }
    else
    {
        return m_tmp_file_name.empty() ? EC_Normal : EC_FileIsNotOpened;
    }
}

bool SomiS3Storage::getPeerStatistics(uint64_t* bytes_received, uint64_t* bytes_sent)
{
    std::shared_lock<std::shared_mutex> r_lock(m_stat_mutex);
    if (bytes_received != nullptr)
    {
        *bytes_received = m_bytes_received;
    }

    if (bytes_sent != nullptr)
    {
        *bytes_sent = m_bytes_sent;
    }

    return true;
}

SomiS3Storage::SomiS3Storage(const SomiLogger& logger,
    const std::string& workPath,
    const std::string& access_key_id,
    const std::string& secret_access_key,
    const std::string& session_token)
: SomiAbstractFileSystemStorage(logger, workPath)
, m_access_key_id(access_key_id)
, m_secret_access_key(secret_access_key)
, m_session_token(session_token)
, m_upload_started(false)
, m_bytes_received(0)
, m_bytes_sent(0)
{
    // empty
}

OFCondition SomiS3Storage::createOpenedTemporaryFile()
{
    // prepare and open temporary file
    m_tmp_file_name = somi::fsutil::getTempFileName(m_workPath);
    m_fstream.open(m_tmp_file_name, std::ios::in | std::ios::out | std::ios::trunc | std::ios::binary);
    if (!m_fstream.is_open())
    {
        unlock();
        _somiVLOG_ERR("SomiS3Storage::createTemporaryFile: can't open temporary file [%s]", m_tmp_file_name.c_str());
        return EC_CantOpenFileForRW;
    }
    return EC_Normal;
}

std::string SomiS3Storage::getFullPath(const std::string& local_path, const std::string& file_name)
{
    std::string full_path;
    full_path.reserve(m_storage_path.length() + 1 + file_name.length());
    full_path.append(m_storage_path);
    if (!local_path.empty())
    {
        full_path.append(1, '/');  // use url path separator here
        full_path.append(local_path);
    }
    full_path.append(1, '/');  // use url path separator here
    full_path.append(file_name);
    // remove double separators
    std::string::iterator new_end = std::unique(full_path.begin(),
        full_path.end(),
        [](char lhs, char rhs)
        {
            return lhs == rhs && lhs == '/';
        });
    full_path.erase(new_end, full_path.end());
    return full_path;
}

OFCondition SomiS3Storage::getHeadersOnly(const std::string& s3_path, std::unordered_map<std::string, std::string>& headers)
{
    std::unique_ptr<SCURL> curl;
    auto cond = prepareCurlIO(s3_path, "HEAD", curl, nullptr, "");
    if (cond.bad())
    {
        return cond;
    }

    auto res = curl_easy_setopt(curl->m_curl, CURLOPT_NOBODY, true);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_NOBODY) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    std::string header_buffer;
    header_buffer.reserve(1024);
    /**
     * Symbol '+' is required to convert lambda to plain C-function pointer (C++11):
     * size_t (*handler)(char *buffer, size_t size, size_t nitems, void *userdata)
     */
    auto handler = +[](char* buffer, size_t size, size_t nitems, void* userdata) -> size_t
    {
        auto _header_buffer = static_cast<std::string*>(userdata);
        _header_buffer->append(buffer, size * nitems);
        return size * nitems;
    };

    res = curl_easy_setopt(curl->m_curl, CURLOPT_HEADERFUNCTION, handler);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_HEADERFUNCTION) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_setopt(curl->m_curl, CURLOPT_HEADERDATA, &header_buffer);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_HEADERDATA) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    auto write_callback = +[](void* ptr, size_t size, size_t nmemb, void* p) -> size_t
    {
        auto _this = static_cast<SomiS3Storage*>(p);
        _this->STORAGE_LOG_DEBUG(std::string(static_cast<const char*>(ptr), size * nmemb).c_str());
        return nmemb * size;
    };

    res = curl_easy_setopt(curl->m_curl, CURLOPT_WRITEFUNCTION, write_callback);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_WRITEFUNCTION) failed: %s\n", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_setopt(curl->m_curl, CURLOPT_WRITEDATA, this);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_WRITEDATA) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_perform(curl->m_curl);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    long http_code = 0;
    res = curl_easy_getinfo(curl->m_curl, CURLINFO_RESPONSE_CODE, &http_code);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_getinfo(CURLINFO_RESPONSE_CODE) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    parseHttpHeaders(header_buffer, headers);

    _somiVLOG_DEBUG("SomiS3Storage::getHeadersOnly: AWS responds with HTTP code: %ld", http_code);
    switch (static_cast<HttpCode>(http_code))
    {
        case HttpCode::OK:
            return EC_Normal;
        case HttpCode::NOT_FOUND:
            return EC_FileNotFound;
        default:
            _somiVLOG_ERR("SomiS3Storage::getHeadersOnly: AWS responds with HTTP code: %ld", http_code);
            return EC_AWSError;
    }

    return EC_Normal;
}

void SomiS3Storage::parseHttpHeaders(const std::string& header_buffer, std::unordered_map<std::string, std::string>& headers)
{
    static const std::string eol = "\r\n";
    static const std::string colon = ": ";
    std::string::size_type pos = 0;
    while (pos < header_buffer.size())
    {
        auto eol_pos = header_buffer.find(eol, pos);
        if (eol_pos == std::string::npos)
        {
            break;
        }
        auto header = header_buffer.substr(pos, eol_pos - pos);
        pos = eol_pos + eol.size();
        auto colon_pos = header.find(colon);
        if (colon_pos == std::string::npos)
        {
            continue;
        }
        std::string name = header.substr(0, colon_pos);
        std::string value = header.substr(colon_pos + colon.size());
        headers[name] = value;
    }
}

std::string SomiS3Storage::getShortDate(time_t t)
{
    struct tm tm_;

#ifdef _MSC_VER
    gmtime_s(&tm_, &t);
#else
    gmtime_r(&t, &tm_);
#endif

    char buf[16];
    auto sz = strftime(buf, sizeof(buf), "%Y%m%d", &tm_);
    return std::string(buf, buf + sz);
}

std::string SomiS3Storage::getISO8601Date(time_t t)
{
    struct tm tm_;

#ifdef _MSC_VER
    gmtime_s(&tm_, &t);
#else
    gmtime_r(&t, &tm_);
#endif

    char buf[32];
    auto sz = strftime(buf, sizeof(buf), "%Y%m%dT%H%M%SZ", &tm_);
    return std::string(buf, buf + sz);
}

std::string SomiS3Storage::prepareCanonicalRequestV4(
    const std::string& verb, const std::string& path, const std::map<std::string, std::string>& hdr_map)
{
    std::string canonical_request;
    canonical_request.reserve(2048);
    canonical_request += verb;
    canonical_request += "\n";
    canonical_request += path;  // todo: urlencode except '/'
    canonical_request += "\n";
    canonical_request += "";  // query; // todo: urlencode
    canonical_request += "\n";
    // add canonical headers
    for (auto& kv : hdr_map)
    {
        canonical_request += somi::strutil::toLower(kv.first);
        canonical_request += ":";
        canonical_request += somi::strutil::trim(kv.second);
        canonical_request += "\n";
    }
    canonical_request += "\n";
    // add signed headers
    for (const auto& kv : hdr_map)
    {
        canonical_request += somi::strutil::toLower(kv.first);
        canonical_request += ";";
    }
    canonical_request.pop_back();  // remove last ';'
    canonical_request += "\n";
    canonical_request += hdr_map.at("X-Amz-Content-Sha256");
    return canonical_request;
}

std::string SomiS3Storage::prepareStringForSignV4(const std::string& canonical_request, time_t t)
{
    std::string string_to_sign;
    string_to_sign.reserve(256);
    string_to_sign += "AWS4-HMAC-SHA256";
    string_to_sign += "\n";
    string_to_sign += getISO8601Date(t);
    string_to_sign += "\n";
    string_to_sign += getShortDate(t);
    string_to_sign += "/";
    string_to_sign += m_region;
    string_to_sign += "/s3/aws4_request";
    string_to_sign += "\n";
    string_to_sign += somi::crypto::DigestSHA256(canonical_request).digest();
    return string_to_sign;
}

std::vector<unsigned char> SomiS3Storage::prepareSigningKeyV4(const std::string& secret_key, time_t t)
{
    std::vector<unsigned char> date_key = somi::crypto::HmacSHA256("AWS4" + secret_key, getShortDate(t)).get();
    std::vector<unsigned char> date_region_key = somi::crypto::HmacSHA256(date_key, m_region).get();
    std::vector<unsigned char> date_region_service_key = somi::crypto::HmacSHA256(date_region_key, "s3").get();
    return somi::crypto::HmacSHA256(date_region_service_key, "aws4_request").get();
}

std::string SomiS3Storage::signV4(const std::vector<unsigned char>& signing_key, const std::string& string_to_sign)
{
    return somi::crypto::HmacSHA256(signing_key, string_to_sign).digest();
}

OFCondition SomiS3Storage::prepareCurlIO(const std::string& s3_path,
    const std::string& verb,
    std::unique_ptr<SCURL>& curl,
    std::istream* istr,
    const std::string& content_type)
{
    std::string url;

    curl = std::make_unique<SCURL>(::curl_easy_init());
    if (curl == nullptr)
    {
        _somiVLOG_ERR("CURL init error: %s", curl_easy_strerror(CURLE_FAILED_INIT));
        return EC_CurlError;
    }

    if (m_url.scheme().typeof() == somi::net::Scheme::Type::aws_s3)
    {
        // use AWS authentication V4
        _somiLOG_DEBUG("Use Amazon S3 authentication V4");
        const std::string host = m_bucket + ".s3.amazonaws.com";
        url = "https://" + host + s3_path;  // s3_path must starts with '/'
        _somiVLOG_DEBUG("SomiS3Storage::prepareCurlIO: url: [%s]", url.c_str());

        time_t t = time(NULL);
        std::map<std::string, std::string> hdr_map;
        hdr_map["Host"] = host;
        if (!content_type.empty())
        {
            hdr_map["Content-Type"] = content_type;
        }
        if (istr)
        {
            auto pos = istr->tellg();
            size_t file_size = static_cast<size_t>(istr->seekg(0, std::ios::end).tellg());
            istr->seekg(pos, std::ios::beg);
            hdr_map["Content-Length"] = std::to_string(file_size);
            hdr_map["X-Amz-Content-Sha256"] = somi::crypto::DigestSHA256(*istr).digest();
        }
        else
        {
            hdr_map["X-Amz-Content-Sha256"] = "UNSIGNED-PAYLOAD";
        }
        hdr_map["X-Amz-Date"] = getISO8601Date(t);
        if (!m_session_token.empty())
        {
            hdr_map["X-Amz-Security-Token"] = m_session_token;
        }
        hdr_map["X-Amz-User-Agent"] = "DICOM_SYSTEMS/1.0";

        auto canonical_request = prepareCanonicalRequestV4(verb, s3_path, hdr_map);
        auto string_for_sign = prepareStringForSignV4(canonical_request, t);
        auto signing_key = prepareSigningKeyV4(m_secret_access_key, t);
        auto signature = signV4(signing_key, string_for_sign);

        std::string signed_headers;
        signed_headers.reserve(128);
        for (const auto& kv : hdr_map)
        {
            curl->m_headers = curl_slist_append(curl->m_headers, (kv.first + ": " + kv.second).c_str());
            signed_headers += somi::strutil::toLower(kv.first);
            signed_headers += ";";
        }
        signed_headers.pop_back();  // remove last ';'
        std::string authorization;
        authorization.reserve(512);
        authorization += "AWS4-HMAC-SHA256 Credential=";
        authorization += m_access_key_id;
        authorization += "/";
        authorization += getShortDate(t);
        authorization += "/";
        authorization += m_region;
        authorization += "/s3/aws4_request, SignedHeaders=";
        authorization += signed_headers;
        authorization += ", Signature=";
        authorization += signature;
        curl->m_headers = curl_slist_append(curl->m_headers, ("Authorization: " + authorization).c_str());
    }
    else
    {
        // use Amazon S3 authentication V2
        _somiLOG_DEBUG("Use Amazon S3 authentication V2");
        url = "https://" + m_url.host().toString() + s3_path;

        if (m_url.port().defined())
        {
            _somiVLOG_DEBUG("Use explicit port: %d", m_url.port().tcp_port());
            auto res = curl_easy_setopt(curl->m_curl, CURLOPT_PORT, static_cast<long>(m_url.port().tcp_port()));
            if (res != CURLE_OK)
            {
                _somiVLOG_ERR("curl_easy_setopt(CURLOPT_PORT) failed: %s", curl_easy_strerror(res));
                return EC_CurlError;
            }
        }

        _somiVLOG_DEBUG("SomiS3Storage::prepareCurlIO: url: [%s]", url.c_str());
        const auto date = getDateForAWS();
        const auto sign_src = verb + "\n\n" + content_type + "\n" + date + "\n/" + m_bucket + s3_path;
        const auto signature = Base64Encode(somi::crypto::HmacSHA1(m_secret_access_key, sign_src).get());
        curl->m_headers = curl_slist_append(curl->m_headers, ("Host: " + m_url.host().toString()).c_str());
        curl->m_headers = curl_slist_append(curl->m_headers, ("Date: " + date).c_str());
        curl->m_headers = curl_slist_append(curl->m_headers, ("Content-Type: " + content_type).c_str());
        curl->m_headers
            = curl_slist_append(curl->m_headers, ("Authorization: AWS " + m_access_key_id + ":" + signature).c_str());
    }

    CURLcode res = curl_easy_setopt(curl->m_curl, CURLOPT_HTTPHEADER, curl->m_headers);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_HTTPHEADER) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_setopt(curl->m_curl, CURLOPT_URL, url.c_str());
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_URL): can't set URL: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_setopt(curl->m_curl, CURLOPT_TIMEOUT, TRANSFER_TIMEOUT_SECONDS);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_TIMEOUT) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_setopt(curl->m_curl, CURLOPT_CONNECTTIMEOUT, CONNECT_TIMEOUT_SECONDS);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_CONNECTTIMEOUT) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_setopt(curl->m_curl, CURLOPT_NOSIGNAL, 1L);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_NOSIGNAL) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_setopt(curl->m_curl, CURLOPT_SSL_VERIFYPEER, 1L);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_SSL_VERIFYPEER) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

#if 0
    if (m_trusted_cert_files.GetCount() > 0)
    {
        _somiVLOG_DEBUG("Found %d CA bundle(-s)", m_trusted_cert_files.GetCount()) res
            = curl_easy_setopt(curl->m_curl, CURLOPT_CAINFO, nullptr);  // avoid of using any "default" CA store.
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_setopt(CURLOPT_CAINFO) failed: %s", curl_easy_strerror(res));
            return EC_CurlError;
        }

        res = curl_easy_setopt(curl->m_curl, CURLOPT_SSLCERTTYPE, "PEM");
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_setopt(CURLOPT_SSLCERTTYPE) failed: %s", curl_easy_strerror(res));
            return EC_CurlError;
        }

        res = curl_easy_setopt(
            curl->m_curl,
            CURLOPT_SSL_CTX_FUNCTION,
            +[](CURL* _curl, void* sslctx, void* parm) -> CURLcode
            {
                auto* _this = static_cast<SomiS3Storage*>(parm);
                return _this->sslCtxHandler(_curl, sslctx);
            });
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_setopt(CURLOPT_SSL_CTX_FUNCTION) failed: %s", curl_easy_strerror(res));
            return EC_CurlError;
        }

        res = curl_easy_setopt(curl->m_curl, CURLOPT_SSL_CTX_DATA, this);
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_setopt(CURLOPT_SSL_CTX_DATA) failed: %s", curl_easy_strerror(res));
            return EC_CurlError;
        }
    }

    if (!m_client_cert_file.empty())
    {
        res = curl_easy_setopt(curl->m_curl, CURLOPT_SSLCERT, m_client_cert_file.c_str());
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_setopt(CURLOPT_SSLCERT) failed: %s", curl_easy_strerror(res));
            return EC_CurlError;
        }
        if (!m_client_key_file.empty())
        {
            res = curl_easy_setopt(curl->m_curl, CURLOPT_SSLKEY, m_client_key_file.c_str());
            if (res != CURLE_OK)
            {
                _somiVLOG_ERR("curl_easy_setopt(CURLOPT_SSLKEY) failed: %s", curl_easy_strerror(res));
                return EC_CurlError;
            }
            if (!m_client_key_password.empty())
            {
                res = curl_easy_setopt(curl->m_curl, CURLOPT_KEYPASSWD, m_client_key_password.c_str());
                if (res != CURLE_OK)
                {
                    _somiVLOG_ERR("curl_easy_setopt(CURLOPT_KEYPASSWD) failed: %s", curl_easy_strerror(res));
                    return EC_CurlError;
                }
            }
        }
    }

    if (!m_tls_ciphers.empty())
    {
        res = curl_easy_setopt(curl->m_curl, CURLOPT_SSLVERSION, m_tls_version);
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_setopt(CURLOPT_SSLVERSION) failed: %s", curl_easy_strerror(res));
            return EC_CurlError;
        }

        res = curl_easy_setopt(curl->m_curl, CURLOPT_SSL_CIPHER_LIST, m_tls_ciphers.c_str());
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_setopt(CURLOPT_SSL_CIPHER_LIST) failed: %s", curl_easy_strerror(res));
            return EC_CurlError;
        }
    }
#endif
    return EC_Normal;
}

OFCondition SomiS3Storage::writeToS3()
{
    size_t file_size;
    auto cond = getOpenedFileSize(file_size);
    if (cond.bad())
    {
        _somiLOG_ERR("SomiS3Storage::writeToS3 size() error");
        return cond;
    }

    _somiVLOG_DEBUG("SomiS3Storage::writeToS3: file_size: %zu", file_size);

    std::unique_ptr<SCURL> curl;
    cond = prepareCurlIO(m_full_path, "PUT", curl, &m_fstream, "application/octet-stream");
    if (cond.bad())
    {
        return cond;
    }

    if (curl == nullptr)
        return EC_MemoryExhausted;

    auto res = curl_easy_setopt(curl->m_curl, CURLOPT_UPLOAD, 1L);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_UPLOAD) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    /**
     * Symbol '+' is required to convert lambda to plain C-function pointer (C++11):
     * size_t (*handler)(char *buffer, size_t size, size_t nitems, void *userdata)
     */
    auto header_callback = +[](char* buffer, size_t size, size_t nitems, void* userdata) -> size_t
    {
        auto header_buffer = static_cast<std::string*>(userdata);
        header_buffer->append(buffer, size * nitems);
        return size * nitems;
    };

    res = curl_easy_setopt(curl->m_curl, CURLOPT_HEADERFUNCTION, header_callback);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_HEADERFUNCTION) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    std::string header_buffer;
    header_buffer.reserve(1024);

    res = curl_easy_setopt(curl->m_curl, CURLOPT_HEADERDATA, &header_buffer);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_HEADERDATA) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    m_upload_started = false;

    auto read_callback = +[](void* ptr, size_t size, size_t nmemb, void* p) -> size_t
    {
        auto arg = static_cast<std::tuple<SomiS3Storage*, CURL*>*>(p);
        auto _this = std::get<0>(*arg);
        auto _curl = std::get<1>(*arg);

        if (!_this->m_fstream.is_open())
        {
            _this->STORAGE_LOG_ERROR("read_callback: File not opened");
            return 0;
        }

        if (_this->m_fstream.eof())
        {
            _this->STORAGE_LOG_ERROR("read_callback: EOF");
            return 0;
        }

        if (!_this->m_fstream.good())
        {
            auto msg = "read_callback: File stream is not good: " + std::to_string(_this->m_fstream.rdstate());
            _this->STORAGE_LOG_ERROR(msg.c_str());
            return 0;
        }

        if (!_this->m_upload_started)
        {
            _this->m_upload_started = true;
            _this->m_fstream.seekg(0, std::ios::beg);
            _this->STORAGE_LOG_DEBUG("read_callback: Upload started");
        }

        _this->m_fstream.read(reinterpret_cast<char*>(ptr), static_cast<std::streamsize>(size * nmemb));
        _this->updateStat(_curl);
        return static_cast<size_t>(_this->m_fstream.gcount());
    };

    res = curl_easy_setopt(curl->m_curl, CURLOPT_READFUNCTION, read_callback);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_READFUNCTION) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    std::tuple<SomiS3Storage*, CURL*> curl_data{ this, curl->m_curl };

    res = curl_easy_setopt(curl->m_curl, CURLOPT_READDATA, &curl_data);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_READDATA) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    auto write_callback = +[](void* ptr, size_t size, size_t nmemb, void* p) -> size_t
    {
        auto arg = static_cast<std::tuple<SomiS3Storage*, CURL*>*>(p);
        auto _this = std::get<0>(*arg);
        auto _curl = std::get<1>(*arg);
        _this->updateStat(_curl);
        _this->STORAGE_LOG_DEBUG(std::string(static_cast<const char*>(ptr), size * nmemb).c_str());
        return nmemb * size;
    };

    res = curl_easy_setopt(curl->m_curl, CURLOPT_WRITEFUNCTION, write_callback);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_WRITEFUNCTION) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_setopt(curl->m_curl, CURLOPT_WRITEDATA, &curl_data);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_WRITEDATA) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    /* Set the size of the file to upload */
    res = curl_easy_setopt(curl->m_curl, CURLOPT_INFILESIZE_LARGE, static_cast<curl_off_t>(file_size));
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_INFILESIZE_LARGE) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_perform(curl->m_curl);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    updateStat(curl->m_curl);

    long http_code;
    res = curl_easy_getinfo(curl->m_curl, CURLINFO_RESPONSE_CODE, &http_code);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_getinfo(CURLINFO_RESPONSE_CODE) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    if (http_code != static_cast<long>(HttpCode::OK))
    {
        _somiVLOG_ERR("AWS responds with HTTP code: %ld", http_code);
        _somiVLOG_ERR("AWS responds with HTTP headers: %s", header_buffer.c_str());
        return EC_AWSError;
    }

    _somiVLOG_DEBUG("Upload completed %s", m_full_path.c_str());

    return EC_Normal;
}

OFCondition SomiS3Storage::readFromS3()
{
    _somiVLOG_DEBUG("SomiS3Storage::readFromS3: [%s]", m_full_path.c_str());
    std::unique_ptr<SCURL> curl;
    auto cond = prepareCurlIO(m_full_path, "GET", curl, nullptr, "");
    if (cond.bad())
    {
        return cond;
    }

    auto write_callback = +[](void* ptr, size_t size, size_t nmemb, void* p) -> size_t
    {
        auto arg = static_cast<std::tuple<SomiS3Storage*, CURL*>*>(p);
        auto _this = std::get<0>(*arg);
        auto _curl = std::get<1>(*arg);

        if (!_this->m_fstream.is_open())
        {
            return 0;
        }

        _this->m_fstream.write(reinterpret_cast<char*>(ptr), static_cast<std::streamsize>(nmemb * size));
        if (!_this->m_fstream.good())
        {
            return 0;
        }
        _this->updateStat(_curl);
        return nmemb * size;
    };

    auto res = curl_easy_setopt(curl->m_curl, CURLOPT_WRITEFUNCTION, write_callback);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_WRITEFUNCTION) failed: %s\n", curl_easy_strerror(res));
        return EC_CurlError;
    }

    std::tuple<SomiS3Storage*, CURL*> curl_data{ this, curl->m_curl };
    res = curl_easy_setopt(curl->m_curl, CURLOPT_WRITEDATA, &curl_data);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_setopt(CURLOPT_WRITEDATA) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    res = curl_easy_perform(curl->m_curl);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    updateStat(curl->m_curl);

    long http_code;
    res = curl_easy_getinfo(curl->m_curl, CURLINFO_RESPONSE_CODE, &http_code);
    if (res != CURLE_OK)
    {
        _somiVLOG_ERR("curl_easy_getinfo(CURLINFO_RESPONSE_CODE) failed: %s", curl_easy_strerror(res));
        return EC_CurlError;
    }

    _somiVLOG_DEBUG("AWS responds with HTTP code: %ld", http_code);
    switch (static_cast<HttpCode>(http_code))
    {
        case HttpCode::OK:
            return EC_Normal;
        case HttpCode::NOT_FOUND:
            return EC_FileNotFound;
        default:
            return EC_AWSError;
    }
}

OFCondition SomiS3Storage::sizeInS3(uint64_t& size)
{
    std::unordered_map<std::string, std::string> headers;
    auto cond = getHeadersOnly(m_full_path, headers);
    if (cond.good())
    {
        auto it_cont_len = headers.find("Content-Length");
        if (it_cont_len != headers.end() && !it_cont_len->second.empty())
        {
            try
            {
                size = std::stoul(it_cont_len->second);
            }
            catch (const std::exception& e)
            {
                _somiVLOG_ERR("SomiS3Storage::sizeInS3: failed to parse integer [%s]", it_cont_len->second.c_str());
                return EC_AWSError;
            }
            return EC_Normal;
        }
        else
        {
            _somiVLOG_ERR("SomiS3Storage::sizeInS3: can't find Content-Length header for [%s]", m_full_path.c_str());
            return EC_AWSError;
        }
    }
    return cond;
}

OFCondition SomiS3Storage::lock() const
{
    return s_named_locker.lock(m_region + "/" + m_bucket + m_full_path);
}

OFCondition SomiS3Storage::unlock() const
{
    return s_named_locker.unlock(m_region + "/" + m_bucket + m_full_path);
}

std::string SomiS3Storage::getDateForAWS()
{
    time_t t;
    struct tm tm_;

    t = std::time(nullptr);

#ifdef _MSC_VER
    gmtime_s(&tm_, &t);
#else
    gmtime_r(&t, &tm_);
#endif
    char buf[128];
    strftime(buf, sizeof(buf) / sizeof(buf[0]), "%a, %d %b %Y %H:%M:%S GMT", &tm_);
    return std::string(buf);
}

void SomiS3Storage::updateStat(CURL* curl)
{
    if (curl == nullptr)
    {
        _somiLOG_ERR("updateStat: null argument is passed");
        return;
    }

    std::unique_lock<std::shared_mutex> wr_lock(m_stat_mutex);
    double n_bytes = 0.0;

    auto res = curl_easy_getinfo(curl, CURLINFO_SIZE_UPLOAD_T, &n_bytes);
    if (res == CURLE_OK)
    {
        m_bytes_sent += static_cast<uint64_t>(n_bytes);
    }
    else
    {
        _somiVLOG_ERR("curl_easy_getinfo(CURLINFO_SIZE_UPLOAD_T) failed: %s", curl_easy_strerror(res));
    }

    res = curl_easy_getinfo(curl, CURLINFO_SIZE_DOWNLOAD_T, &n_bytes);
    if (res == CURLE_OK)
    {
        m_bytes_received += static_cast<uint64_t>(n_bytes);
    }
    else
    {
        _somiVLOG_ERR("curl_easy_getinfo(CURLINFO_SIZE_DOWNLOAD_T) failed: %s", curl_easy_strerror(res));
    }
}
