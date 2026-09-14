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

#include <somi/dicom/named_locker.h>
#include <somi/dicom/file_container.h>
#include <ctype.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <somi/dicom/callback_stream.h>
#include <somi/dicom/datastorage.h>
#include <somi/dicom/error.h>
#include <somi/logfactory.h>
#include <somi/utils/zip/streaming_zip.h>
#include <somi/utils/zip/zip_stream_wrapper.h>
#include <algorithm>
#include <istream>
#include <memory>
#include <string>

#define CHUNK_SIZE 4096

static SomiNamedLocker s_named_locker;

/*
 * Find Case Insensitive Sub String in a given substring
 */
static size_t findCaseInsensitive(std::string data, std::string toSearch, size_t pos = 0)
{
    // Convert complete given String to lower case
    std::transform(data.begin(), data.end(), data.begin(), ::tolower);
    // Convert complete given Sub String to lower case
    std::transform(toSearch.begin(), toSearch.end(), toSearch.begin(), ::tolower);
    // Find sub string in given string
    return data.find(toSearch, pos);
}

// deContainer implementation

SomiContainer::SomiContainer(const SomiLogger& logger, std::shared_ptr<SomiDataStorage> data_storage)
: SomiLogger(logger)
, m_data_storage(data_storage)
, m_ostream(this)
{
}

void SomiContainer::lock(const std::string& doc_name)
{
    if (!m_data_storage->getStoragePath().empty())
    {
        auto lock_path = m_data_storage->getStoragePath() + getContainerPath() + doc_name;
        s_named_locker.lock(lock_path);
    }
}

void SomiContainer::unlock(const std::string& doc_name)
{
    if (!m_data_storage->getStoragePath().empty())
    {
        auto lock_path = m_data_storage->getStoragePath() + getContainerPath() + doc_name;
        s_named_locker.unlock(lock_path);
    }
}

OFCondition SomiContainer::storeDocument(std::istream& is)
{
    auto current = is.tellg();
    is.seekg(0, std::ios::end);
    auto size = is.tellg();
    is.seekg(current, std::ios::beg);

    char buf[CHUNK_SIZE];
    while (is)
    {
        is.read(buf, sizeof(buf));
        auto n = is.gcount();
        size -= n;
        if (n > 0)
        {
            auto cond = storeDocument(reinterpret_cast<const uint8_t*>(&buf[0]), static_cast<size_t>(n));
            if (cond.bad())
            {
                return cond;
            }
        }
    }

    if (size != 0)
    {
        _somiVLOG_ERR("deContainer::storeDocument: size mismatch: %ld, %u", static_cast<long>(size), is.rdstate());
        return EC_CantReadFromFile;
    }
    return EC_Normal;
}

OFCondition SomiContainer::readDocument(std::ostream& os)
{
    size_t size;
    auto cond = readDocumentSize(size);
    if (cond.bad())
    {
        return cond;
    }

    char buf[CHUNK_SIZE];
    while (size != 0)
    {
        auto n = size > sizeof(buf) ? sizeof(buf) : size;
        cond = readDocument(reinterpret_cast<uint8_t*>(&buf[0]), n);
        if (cond.bad())
        {
            return cond;
        }
        if (!os.write(buf, static_cast<std::streamsize>(n)))
        {
            return EC_CantWriteToFile;
        }
        size -= n;
    }
    return EC_Normal;
}

std::ostream& SomiContainer::getOstream()
{
    return m_ostream;
}

bool SomiContainer::getPeerStatistics(uint64_t* bytes_received, uint64_t* bytes_sent)
{
    if (m_data_storage)
    {
        return m_data_storage->getPeerStatistics(bytes_received, bytes_sent);
    }
    else
    {
        return false;
    }
}

ssize_t SomiContainer::onDataAvailable(const uint8_t* data, size_t data_size)
{
    auto cond = storeDocument(data, data_size);
    if (cond.bad())
    {
        _somiVLOG_ERR("deContainer::m_ostream: failed to store document: %s", cond.text());
        return -1;
    }
    return static_cast<ssize_t>(data_size);
}

// SomiFileSystemContainer implementation

SomiFileSystemContainer::SomiFileSystemContainer(const SomiLogger& logger, std::shared_ptr<SomiDataStorage> data_storage)
: SomiContainer(logger, data_storage)
{
    m_offset = 0;
}

std::shared_ptr<SomiContainer> SomiFileSystemContainer::createInstance(
    const SomiLogger& logger, std::shared_ptr<SomiDataStorage> data_storage)
{
    return std::shared_ptr<SomiContainer>(new SomiFileSystemContainer(logger, data_storage),
        [](SomiContainer* container)
        {
            container->close();
            delete container;
        });
}

OFCondition SomiFileSystemContainer::check(const somi::net::Address& url)
{
    return m_data_storage->check(url);
}

OFCondition SomiFileSystemContainer::open(const std::string& path)
{
    _somiVLOG_DEBUG("SomiFileSystemContainer::open: %s", path.c_str());
    m_path = path;
    return EC_Normal;
}

OFCondition SomiFileSystemContainer::beginDocument(const std::string& doc_name, Mode mode)
{
    _somiVLOG_DEBUG("SomiFileSystemContainer::beginDocument: %s", doc_name.c_str());
    m_offset = 0;
    return m_data_storage->open(
        m_path, doc_name, mode == Mode::Write ? SomiDataStorage::Mode::Truncate : SomiDataStorage::Mode::Read);
}

OFCondition SomiFileSystemContainer::storeDocument(const uint8_t* data, size_t size)
{
    auto cond = m_data_storage->write(m_offset, data, size);
    if (cond.good())
    {
        m_offset += size;
    }
    return cond;
}

OFCondition SomiFileSystemContainer::readDocument(uint8_t* data, size_t& size)
{
    auto cond = m_data_storage->read(m_offset, data, size);
    if (cond.good())
    {
        m_offset += size;
    }
    return cond;
}

OFCondition SomiFileSystemContainer::readDocumentSize(size_t& size)
{
    return m_data_storage->size(size);
}

OFCondition SomiFileSystemContainer::endDocument()
{
    _somiLOG_DEBUG("SomiFileSystemContainer::endDocument");
    return m_data_storage->close();
}

OFCondition SomiFileSystemContainer::documentExists(const std::string& doc_name)
{
    return m_data_storage->exists(m_path, doc_name);
}

OFCondition SomiFileSystemContainer::validate(
    const std::vector<std::string>& /*saved_item_int_names*/, std::vector<std::string>& /*successfully_saved_int_names*/)
{
    return EC_NotYetImplemented;
}

OFCondition SomiFileSystemContainer::close()
{
    if (!m_data_storage || !m_data_storage->isOpen())
    {
        _somiLOG_DEBUG("SomiFileSystemContainer::close: data storage is not opened or already closed");
        return EC_Normal;
    }
    return m_data_storage->close();
}

const std::string& SomiFileSystemContainer::getContainerPath() const
{
    return m_path;
}

// SomiZipDataStorageStreamWrapper declaration

class SomiZipDataStorageStreamWrapper : public SomiZipStreamWrapper
{
public:
    SomiZipDataStorageStreamWrapper(std::shared_ptr<SomiDataStorage> ds);
    bool good() override;
    SomiZipStreamWrapper& write(const char* s, size_t n) override;
    SomiZipStreamWrapper& seekp(ssize_t off, SeekDir dir) override;
    ssize_t tellp() override;
    SomiZipStreamWrapper& read(char* s, size_t n) override;
    SomiZipStreamWrapper& seekg(ssize_t off, SeekDir dir) override;
    ssize_t tellg() override;
    ssize_t gcount() const override;

private:
    ssize_t m_wr_pos, m_rd_pos;
    std::shared_ptr<SomiDataStorage> m_ds;
    bool m_good;
    ssize_t m_last_read;

    SomiZipStreamWrapper& seek(ssize_t off, SeekDir dir, ssize_t& pos);
};

// SomiZipDataStorageStreamWrapper implementation

SomiZipDataStorageStreamWrapper::SomiZipDataStorageStreamWrapper(std::shared_ptr<SomiDataStorage> ds)
: m_wr_pos(0)
, m_rd_pos(0)
, m_ds(ds)
, m_good(true)
, m_last_read(0)
{
}

bool SomiZipDataStorageStreamWrapper::good()
{
    return m_good;
}

SomiZipStreamWrapper& SomiZipDataStorageStreamWrapper::write(const char* s, size_t n)
{
    if (n > 0)
    {
        m_good = m_ds->write(static_cast<size_t>(m_wr_pos), reinterpret_cast<const uint8_t*>(s), n).good();
        if (m_good)
        {
            m_wr_pos += static_cast<ssize_t>(n);
        }
    }
    else
    {
        m_good = true;
    }
    return *this;
}

SomiZipStreamWrapper& SomiZipDataStorageStreamWrapper::seekp(ssize_t off, SeekDir dir)
{
    seek(off, dir, m_wr_pos);
    return *this;
}

ssize_t SomiZipDataStorageStreamWrapper::tellp()
{
    return m_wr_pos;
}

ssize_t SomiZipDataStorageStreamWrapper::gcount() const
{
    return m_last_read;
}

SomiZipStreamWrapper& SomiZipDataStorageStreamWrapper::read(char* s, size_t n)
{
    if (n > 0)
    {
        size_t n_read = n;
        m_good = m_ds->read(static_cast<size_t>(m_rd_pos), reinterpret_cast<uint8_t*>(s), n_read).good();
        m_good &= (n_read == n);
        m_rd_pos += static_cast<ssize_t>(n_read);
        m_last_read = static_cast<ssize_t>(n_read);
    }
    else
    {
        m_good = true;
        m_last_read = 0;
    }
    return *this;
}

SomiZipStreamWrapper& SomiZipDataStorageStreamWrapper::seekg(ssize_t off, SeekDir dir)
{
    return seek(off, dir, m_rd_pos);
}

SomiZipStreamWrapper& SomiZipDataStorageStreamWrapper::seek(ssize_t off, SeekDir dir, ssize_t& pos)
{
    switch (dir)
    {
        case SeekDir::beg:
            pos = off;
            break;

        case SeekDir::cur:
            pos += off;
            break;

        case SeekDir::end:
        {
            uint64_t sz;
            m_good = m_ds->size(sz).good();
            if (!m_good)
            {
                return *this;
            }

            pos = static_cast<int64_t>(sz) + off;
            break;
        }
        default:
            m_good = false;
    }
    return *this;
}

ssize_t SomiZipDataStorageStreamWrapper::tellg()
{
    return m_rd_pos;
}

// SomiZipFileContainer implementation

SomiZipFileContainer::SomiZipFileContainer(const SomiLogger& logger, std::shared_ptr<SomiDataStorage> data_storage)
: SomiContainer(logger, data_storage)
, m_mode(Mode::Read)
{
}

std::shared_ptr<SomiContainer> SomiZipFileContainer::createInstance(
    const SomiLogger& logger, std::shared_ptr<SomiDataStorage> data_storage)
{
    return std::shared_ptr<SomiContainer>(new SomiZipFileContainer(logger, data_storage),
        [](SomiContainer* container)
        {
            container->close();
            delete container;
        });
}

OFCondition SomiZipFileContainer::check(const somi::net::Address& url)
{
    return m_data_storage->check(url);
}

OFCondition SomiZipFileContainer::open(const std::string& path)
{
    // Check if path contains a zip file name,
    // for example, the path /tmp/zipfile.zip contains a zip file name zipfile.zip
    // and a path /tmp which is local for the data storage.
    _somiVLOG_DEBUG("SomiZipFileContainer::open: %s", path.c_str());
    const std::string ext = ".zip";
    auto pos = findCaseInsensitive(path, ext);
    if (pos == std::string::npos || (path.size() - pos > ext.size()))
    {
        somiVLOG_ERR("SomiZipFileContainer::open: invalid zip file name [%s]", path.c_str());
        return EC_InvalidZipFileName;
    }

    // local path and zip name without entry name
    const auto local_path_and_zip_name = path.substr(0, pos + ext.size());

    // find the separator between local path and zip name
    const auto sep_pos = local_path_and_zip_name.rfind("/");

    // local path without zip name
    std::string local_path;
    // zip name without local path
    std::string zip_name;

    if (sep_pos == std::string::npos)
    {
        local_path = "";
        zip_name = local_path_and_zip_name;
    }
    else
    {
        local_path = local_path_and_zip_name.substr(0, sep_pos);
        zip_name = local_path_and_zip_name.substr(sep_pos + 1);
    }

    // Open data storage for local path, the storage url is passed to check() method.
    auto cond = m_data_storage->open(local_path, zip_name, SomiDataStorage::Mode::Write);
    if (cond.bad())
    {
        somiVLOG_ERR("SomiZipFileContainer::open: failed to open local path [%s]", local_path.c_str());
        return cond;
    }

    // Create streaming zip object
    m_zip = std::make_unique<SomiStreamingZip>(std::make_unique<SomiZipDataStorageStreamWrapper>(m_data_storage));

    // Read central zip directory and return result
    cond = m_zip->readCentralDirectory() ? EC_Normal : EC_ReadCentralDirectoryFailed;
    if (cond.bad())
    {
        somiLOG_ERR("SomiZipFileContainer::open: failed to read central directory");
    }
    m_container_path = local_path_and_zip_name;
    return cond;
}

OFCondition SomiZipFileContainer::beginDocument(const std::string& doc_name, SomiZipFileContainer::Mode mode)
{
    _somiVLOG_DEBUG("SomiZipFileContainer::beginDocument: %s", doc_name.c_str());
    std::string entry_name;
    if (doc_name.empty())
    {
        _somiLOG_ERR("SomiZipFileContainer::beginDocument: empty entry name");
        return EC_InvalidZipEntryPath;
    }

    if (doc_name.size() > 1 && doc_name[0] == '/')  // remove leading slash if any
    {
        entry_name = doc_name.substr(1);
    }
    else
    {
        entry_name = doc_name;
    }

    m_mode = mode;

    switch (m_mode)
    {
        case Mode::Read:
            if (!m_zip->openEntryForReading(entry_name))
            {
                return EC_InvalidZipEntryPath;
            }
            break;
        case Mode::Write:
            if (!m_zip->addHeader(entry_name))
            {
                _somiVLOG_ERR("SomiZipFileContainer::beginDocument: failed to add header [%s]", entry_name.c_str());
                return EC_AddZipHeaderFailed;
            }
            break;
        default:
            return EC_IllegalParameter;
    }
    return EC_Normal;
}

OFCondition SomiZipFileContainer::storeDocument(const uint8_t* data, size_t size)
{
    if (!m_zip->addBody(data, size))
    {
        _somiLOG_ERR("SomiZipFileContainer::storeDocument: failed to add body");
        return EC_AddZipBodyFailed;
    }
    return EC_Normal;
}

OFCondition SomiZipFileContainer::readDocument(uint8_t* data, size_t& size)
{
    auto result = m_zip->readEntry(data, size);
    if (result == SomiStreamingZip::ZStreamState::EndOfStream || result == SomiStreamingZip::ZStreamState::Continue)
    {
        return EC_Normal;
    }
    _somiVLOG_ERR("SomiZipFileContainer::readDocument: failed to read entry: %d", static_cast<int>(result));
    return EC_ReadZipEntryFailed;
}

OFCondition SomiZipFileContainer::readDocumentSize(size_t& size)
{
    if (m_zip->getReadingEntryUncompressedSize(size))
    {
        return EC_Normal;
    }
    return EC_ReadZipEntryFailed;
}

OFCondition SomiZipFileContainer::endDocument()
{
    _somiLOG_DEBUG("SomiZipFileContainer::endDocument");
    switch (m_mode)
    {
        case Mode::Read:
            m_zip->closeReadingEntry();
            break;
        case Mode::Write:
            if (!m_zip->addFooter())
            {
                _somiLOG_ERR("SomiZipFileContainer::endDocument: failed to add footer");
                return EC_AddZipFooterFailed;
            }
            break;
        default:
            return EC_IllegalParameter;
            break;
    }
    return EC_Normal;
}

OFCondition SomiZipFileContainer::documentExists(const std::string& doc_name)
{
    std::string entry_name;
    if (doc_name.empty())
    {
        _somiLOG_ERR("SomiZipFileContainer::documentExists: empty entry name");
        return EC_InvalidZipEntryPath;
    }

    if (doc_name.size() > 1 && doc_name[0] == '/')  // remove leading slash if any
    {
        entry_name = doc_name.substr(1);
    }
    else
    {
        entry_name = doc_name;
    }

    return m_zip->isEntryExists(entry_name) ? EC_Normal : EC_InvalidZipEntryPath;
}

// todo: implement this method!
OFCondition SomiZipFileContainer::validate(
    const std::vector<std::string>& /*saved_item_int_names*/, std::vector<std::string>& /*successfully_saved_int_names*/)
{
    return EC_NotYetImplemented;
}

OFCondition SomiZipFileContainer::close()
{
    _somiLOG_DEBUG("SomiZipFileContainer::close");
    if (!m_zip)
    {
        _somiLOG_DEBUG("SomiZipFileContainer::close: zip file is not opened or already closed");
        return EC_Normal;
    }
    _somiLOG_DEBUG("Adding central directory...");
    OFCondition result_zip = EC_Normal;
    if (!m_zip->addCentralDirectory())
    {
        _somiLOG_ERR("Error adding central directory");
        result_zip = EC_AddCentralDirectoryFailed;
    }
    _somiLOG_DEBUG("Central directory has been added");
    m_zip.reset();
    auto result_close = m_data_storage->close();

    return result_zip.bad() ? result_zip : result_close;
}

const std::string& SomiZipFileContainer::getContainerPath() const
{
    return m_container_path;
}