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

#include <somi/config.h>
#include <somi/utils/fsutils.h>
#include <somi/vendor.h>
#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#ifdef HAVE_SYS_TYPES_H
#include <sys/types.h>
#endif
#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif
#ifdef HAVE_STAT_H
#include <stat.h>
#endif
#ifdef HAVE_IO_H
#include <io.h> /* for access() on Win32 */
#endif
#ifdef HAVE_SYS_STAT_H
#include <sys/stat.h>
#endif
#ifdef HAVE_SYS_STATVFS_H
#include <sys/statvfs.h>
#endif

#ifdef HAVE_WINDOWS_H
#include <windows.h>
#include <winbase.h>
#include <direct.h>
#include <process.h>
#else
#include <fcntl.h>
#include <dirent.h>
#endif
#include <string.h>
#include <atomic>
#include <algorithm>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#ifdef _MSC_VER
#define __ENTRY_NAME(x) x.name
#else
#define __ENTRY_NAME(x) x->d_name
#endif

namespace somi
{

namespace fsutil
{

// SomiSafeFile
SomiSafeFile::SomiSafeFile(std::string file_name)
: m_file_name(std::move(file_name))
, m_tmp_file(getTempFileName("/var/" VENDOR_SPECIFIC_PATH "/work/"))
, m_changing(false)
{
}

SomiSafeFile::~SomiSafeFile()
{
    cancel();
}

const std::string& SomiSafeFile::getWorkFileName() const
{
    return m_tmp_file;
}

bool SomiSafeFile::begin()
{
    if (m_changing)
        // already began
        return false;

    m_changing = true;

    return true;
}

bool SomiSafeFile::cancel()
{
    if (!m_changing)
        return false;

    return ::unlink(m_tmp_file.c_str()) == 0;
}

bool SomiSafeFile::commit()
{
    if (!m_changing)
        return false;

    std::string bak_name = m_file_name + ".bak";

    if (!copyFile(m_file_name, bak_name))
        return false;

    if (!copyFile(m_tmp_file, m_file_name, true))
        return false;

    m_changing = false;

    if (::unlink(m_tmp_file.c_str()))
    {
        // DSYSUTL_WARN("Can't unlink file: " << m_tmp_file);
    }
    return true;
}

// SomiAutoDeleteFile
SomiAutoDeleteFile::SomiAutoDeleteFile(const std::string& file_name, const char* mode) : m_file_name(file_name)
{
#ifdef FD_CLOEXEC
    m_f = fopen(m_file_name.c_str(), mode ? mode : "ae");
#else
    m_f = fopen(m_file_name.c_str(), mode ? mode : "a");
#endif
}

SomiAutoDeleteFile::~SomiAutoDeleteFile()
{
    if (m_f)
    {
        fclose(m_f);
    }
    if (m_file_name.length())
    {
        ::unlink(m_file_name.c_str());
    }
}

bool copyFile(std::string src, std::string dst, bool useLink, bool followSrcSymLink)
{
#ifdef _MSC_VER
    if (useLink && CreateHardLinkA(dst.c_str(), src.c_str(), NULL))
    {
        return true;
    }
    if (CopyFileA(src.c_str(), dst.c_str(), FALSE))
    {
        return true;
    }
    return false;
#else
    struct stat st;
    char buf[4096];

    if (followSrcSymLink)
    {
        do
        {
            if (lstat(src.c_str(), &st))
            {
                // DSYSUTL_ERROR("Failed to get file stat " << src);
                return false;
            }
            if (!S_ISLNK(st.st_mode))
                break;

            ssize_t llen = ::readlink(src.c_str(), buf, sizeof(buf) - 1);

            if (llen > 0)
            {
                src.assign(buf, static_cast<size_t>(llen));
            }
            else
            {
                // DSYSUTL_ERROR("::readlink failed for '" << src << "'");
                return false;
            }
        } while (true);
    }

    if (stat(dst.c_str(), &st) == 0 && !S_ISDIR(st.st_mode))
    {
        ::unlink(dst.c_str());
    }
    if (useLink && !::link(src.c_str(), dst.c_str()))
    {
        return true;
    }
    // try to copy
    bool ret = false;

    int fin = ::open(src.c_str(), O_RDONLY);
    if (fin >= 0)
    {
        int fout = ::open(dst.c_str(), O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR | S_IRGRP);
        if (fout >= 0)
        {
            ssize_t bytes;

            while ((bytes = ::read(fin, buf, sizeof(buf))) > 0)
            {
                if (::write(fout, buf, static_cast<size_t>(bytes)) != bytes)
                {
                    // DSYSUTL_ERROR("Failed to write " << bytes << " bytes to " << dst << ", errno=" << errsv);
                    ::close(fout);
                    ::close(fin);
                    return false;
                }
            }
            ::close(fout);
            ret = true;
        }
        else
        {
            // DSYSUTL_ERROR("Can't open destination file: " << dst);
        }
        ::close(fin);
    }
    else
    {
        // DSYSUTL_ERROR("Can't open source file: " << src);
    }
    return ret;
#endif
}

bool pathExists(std::string path, int _type)
{
    struct stat st;

    if (::stat(trimPathDelimiter(path).c_str(), &st))
    {
        return false;
    }

    switch (_type)
    {
        case 1:
            return (st.st_mode & S_IFREG) != 0;
        case 2:
            return (st.st_mode & S_IFDIR) != 0;
    }
    return true;
}

std::string getTempFileName(std::string path)
{
    char date_buff[64], filename_buff[256];

    static std::atomic_ulong seq = { 0 };

    time_t now = time(0);
    struct tm t;

#ifdef _MSC_VER
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif

    strftime(date_buff, sizeof(date_buff) - 1, "%Y%d%m%H%M%S", &t);
    sprintf(filename_buff, "WRK%s%lux%d%d", date_buff, seq++, getpid(), rand());

    if (path.length())
        return addElementToFilePath(path, filename_buff);

    return filename_buff;
}

std::string& addPathDelimiter(std::string& path)
{
    if (!path.length() || (path[path.length() - 1] != '/' && path[path.length() - 1] != '\\'))
        path += std::filesystem::path::preferred_separator;

    return path;
}

std::string& trimPathDelimiter(std::string& path)
{
    path.erase(std::find_if(path.rbegin(),
                   path.rend(),
                   [](int ch)
                   {
                       return ch != '\\' && ch != '/';
                   })
                   .base(),
        path.end());

    return path;
}

std::string& trimLastPathName(std::string& path)
{
    // remove all trailing non path delimiters
    path.erase(std::find_if(path.rbegin(),
                   path.rend(),
                   [](int ch)
                   {
                       return ch == '/' || ch == '\\';
                   })
                   .base(),
        path.end());

    // now remove all trailing delimiters
    return trimPathDelimiter(path);
}

std::string addElementToFilePath(const std::string& path, const std::string& element)
{
    if (!path.length() || (path[path.length() - 1] != '/' && path[path.length() - 1] != '\\'))
    {
        return path + std::filesystem::path::preferred_separator + element;
    }

    return path + element;
}

// make directory with reasonable permissions for OS
bool makeDirectory(std::string path)
{
    int result;

    // delete stuff after trailing slash
    if (trimLastPathName(path).length() == 0)
    {
        // nothing to do
        return true;
    }
#ifdef HAVE_WINDOWS_H
    result = _mkdir(path.c_str());
#else  /* _WINDOWS */
    result = mkdir(path.c_str(), 0770);
#endif /* _WINDOWS */
    int errsv = errno;
    if (!result || errsv == EEXIST)
    {
        // we created it or its already there, don't need to do anything
        return true;
    }
    // we couldn't make it, try one level higher in the directory path
    if (!makeDirectory(path))
    {
        // failed to make a higher directory
        return false;
    }
    // try our level again
#ifdef HAVE_WINDOWS_H
    result = _mkdir(path.c_str());
#else  /* _WINDOWS */
    result = mkdir(path.c_str(), 0770);
#endif /* _WINDOWS */

    return result == 0;
}

// remove directory recursively
bool removeDirectory(std::string path, unsigned int* count, uint64_t* size)
{
#ifdef _MSC_VER
    intptr_t dir;
    const struct _finddata_t entryp;
#else
    DIR* dir;
    const struct dirent* entryp;
#endif

    struct stat st;

    if (!trimPathDelimiter(path).length())
        return false;

#ifdef _MSC_VER
    std::string strPath = path + std::filesystem::path::preferred_separator + "*.*";

    if ((dir = _findfirst(strPath.c_str(), &entryp)) != -1L)
    {
        while (_findnext(dir, &entryp) == 0)
        {
#else
    if ((dir = opendir(path.c_str())) != NULL)
    {
        while ((entryp = readdir(dir)))
        {
#endif
            std::string filePath = path + std::filesystem::path::preferred_separator + __ENTRY_NAME(entryp);

            if (!strcmp(__ENTRY_NAME(entryp), ".") || !strcmp(__ENTRY_NAME(entryp), ".."))
            {
                continue;
            }

#ifndef _MSC_VER
            if (::lstat(filePath.c_str(), &st))
#else
            if (::stat(filePath.c_str(), &st))
#endif
            {
                // DSYSUTL_ERROR("Failed to stat on " << filePath << " errno=" << errno);
                continue;
            }

            if (st.st_mode & S_IFDIR)
            {
                if (!removeDirectory(filePath, count, size))
                {
                    // DSYSUTL_ERROR("Unable to delete subdir: " << filePath);
                    return false;
                }
            }
            else
            {
                if (size)
                {
#if 0
                    uint64_t fileSize = 0;

                    if (getFileSize(filePath.c_str(), &fileSize))
                    {
                        *size += fileSize;
                    }
#else
                    // reuse result of prev stat(...), may be bad idea and better to use getFileSize with links support
                    *size += static_cast<uint64_t>(st.st_size);
#endif
                }
                if (::unlink(filePath.c_str()))
                {
                    // DSYSUTL_ERROR("Unable to delete file: " << filePath << ", " << errsv);
                    return false;
                }
                if (count)
                    (*count)++;
            }
        }
#ifdef _MSC_VER
        _findclose(dir);
#else
        closedir(dir);
#endif
    }

    bool delRes = rmdir(path.c_str()) == 0;

    if (!delRes)
    {
        // int errsv = errno;
        // DSYSUTL_ERROR("Unable to delete dir: " << normPath << ", " << errsv);
    }
    return delRes;
}

// remove file or directory recursively, can follow and remove symbolic links
bool removeFileDir(std::string path, bool followSymLink)
{
    struct stat st;

    if (!trimPathDelimiter(path).length())
        return false;

#ifndef _MSC_VER
    if (::lstat(path.c_str(), &st))
#else
    if (::stat(path.c_str(), &st))
#endif
    {
        int errsv = errno;
        return errsv == ENOENT;
    }

    if (st.st_mode & S_IFDIR)
    {
        return removeDirectory(path);
    }

#ifndef _MSC_VER
    if (followSymLink && S_ISLNK(st.st_mode))
    {
        char buf[4096];

        ssize_t llen = ::readlink(path.c_str(), buf, sizeof(buf) - 1);

        if (::unlink(path.c_str()))
            return false;

        if (llen > 0)
        {
            path.assign(buf, static_cast<size_t>(llen));
            if (!removeFileDir(path, true))
            {
                // int errsv = errno;
                // DSYSUTL_ERROR("Failed to remove entry '" << buf << "' (" << normPath << ")" << ", " << errsv);
                return false;
            }
        }
        else
        {
            // int errsv = errno;
            // DSYSUTL_ERROR("::readlink failed for '" << normPath << "'" << ", " << errsv);
            return false;
        }
        return true;
    }
#endif

    bool delRes = ::unlink(path.c_str()) == 0;

    if (!delRes)
    {
        // int errsv = errno;
        // DSYSUTL_ERROR("Unable to unlink path: " << normPath << ", " << errsv);
    }
    return delRes;
}

// get file/directory modification timestamp
bool getFileMTime(std::string path, time_t& mtime)
{
    struct stat st;

#ifndef _MSC_VER
    if (::lstat(path.c_str(), &st))
#else
    if (::stat(path.c_str(), &st))
#endif
    {
        return false;
    }

    mtime = st.st_mtime;

    return true;
}

// get file/directory modification timestamp with milliseconds precision
bool getFileMTimeMillis(std::string path, uint64_t& mtime_ms)
{
#ifndef _MSC_VER
    struct stat st;
    if (::lstat(path.c_str(), &st) == 0)
    {
        mtime_ms = static_cast<uint64_t>(st.st_mtim.tv_sec * 1000 + st.st_mtim.tv_nsec / 1000000);
        return true;
    }
#else
#define WIN_FILETIME_MSEC_TO_UNIX_EPOCH 11644473600000ULL

    FILETIME ftCreate;

    HANDLE hFile = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    if (!GetFileTime(hFile, &ftCreate, NULL, NULL))
    {
        return false;
    }

    mtime_ms
        = (((((uint64_t) ftCreate.dwHighDateTime) << 32) | ftCreate.dwLowDateTime) / 10000) - WIN_FILETIME_MSEC_TO_UNIX_EPOCH;
#endif

    return false;
}

// get file size in bytes, can follow symbolic links
bool getFileSize(std::string path, uint64_t* size, bool followSymLink)
{
    struct stat st;

#ifndef _MSC_VER
    if (::lstat(path.c_str(), &st))
#else
    if (::stat(path.c_str(), &st))
#endif
    {
        return false;
    }

    if (st.st_mode & S_IFDIR)
    {
        // can't get directory size
        return false;
    }

#ifndef _MSC_VER
    if (followSymLink && S_ISLNK(st.st_mode))
    {
        char buf[4096];

        ssize_t llen = ::readlink(path.c_str(), buf, sizeof(buf) - 1);

        if (llen > 0)
        {
            path.assign(buf, static_cast<size_t>(llen));
            if (!getFileSize(path, size, followSymLink))
            {
                // DSYSUTL_ERROR("Failed to get file size '" << buf << "' (" << path << ")");
                return false;
            }
            return true;
        }
        else
        {
            // DSYSUTL_ERROR("::readlink failed for '" << path << "'");
            return false;
        }
    }
#endif
    if (size)
        *size = static_cast<uint64_t>(st.st_size);

    return true;
}

// get file extension
std::string extractFileExt(const std::string& file)
{
    size_t p = file.find_last_of('.');
    if (p == std::string::npos || (++p) == std::string::npos)
        return "";

    return file.substr(p);
}

// return base name of file
std::string extractFileName(const std::string& file, bool removePath)
{
    if (file.length() == 0)
        return "";

    ssize_t dotPos = -1, sepPos = -1;
    for (size_t i = file.length(); i > 0; i--)
    {
        if (file[i - 1] == '.')
        {
            if (dotPos < 0)
                dotPos = static_cast<ssize_t>(i - 1);
        }
        else if (file[i - 1] == '/' || file[i - 1] == '\\')
        {
            sepPos = static_cast<ssize_t>(i - 1);
            break;
        }
    }

    if (dotPos < 0)
    {
        if (sepPos < 0)
            return file;
        return removePath ? file.substr(static_cast<size_t>(sepPos) + 1) : file;
    }

    if (sepPos < 0 || !removePath)
        return file.substr(0, static_cast<size_t>(dotPos));

    return file.substr(static_cast<size_t>(sepPos) + 1, static_cast<size_t>(dotPos - sepPos - 1));
}

#ifdef _MSC_VER
bool getDiskSizeInfo(const std::string& path, uint64_t* total_bytes, uint64_t* bytes_free)
{
    uint64_t i64FreeBytesToCaller, i64TotalBytes, i64FreeBytes;

    if (!GetDiskFreeSpaceExA(path.c_str(),
            (PULARGE_INTEGER) &i64FreeBytesToCaller,
            (PULARGE_INTEGER) &i64TotalBytes,
            (PULARGE_INTEGER) &i64FreeBytes))
    {
        return false;
    }
    if (bytes_free)
        *bytes_free = i64FreeBytesToCaller;
    if (total_bytes)
        *total_bytes = i64TotalBytes;

    return true;
}
#else
bool getDiskSizeInfo(const std::string& path, uint64_t* total_bytes, uint64_t* bytes_free)
{
    struct statvfs st;

    if (statvfs(path.c_str(), &st))
    {
        // int errsv = errno;
        //  DSYSUTL_ERROR("Can't get media free bytes, path='" << path << "', errno=" << errsv);
        return false;
    }

    uint64_t input_units = st.f_frsize ? st.f_frsize : st.f_bsize;

    if (bytes_free)
    {
        *bytes_free = st.f_bavail * input_units;
    }

    if (total_bytes)
    {
        *total_bytes = st.f_blocks * input_units;
    }

    return true;
}
#endif

// removes unsafe chars (".", "//") from the file name
std::string getSafeFileName(const std::string& name)
{
    std::string s;

    std::remove_copy_if(name.begin(),
        name.end(),
        std::back_inserter(s),
        [](char c)
        {
            return !(isalnum(c) || c == '_' || c == '-');
        });

    return s;
}

bool readDirectory(std::string path, std::vector<std::string>& files, bool append)
{
#ifdef _MSC_VER
    intptr_t dir;
    struct _finddata_t entryp;
#else
    DIR* dir;
    struct dirent* entryp;
#endif

    if (!append)
        files.clear();

    if (!trimPathDelimiter(path).length())
        return false;

#ifdef _MSC_VER
    std::string strPath = path + std::filesystem::path::preferred_separator + "*.*";
    if ((dir = _findfirst(strPath.c_str(), &entryp)) != -1L)
    {
        while (_findnext(dir, &entryp) == 0)
        {
#else
    if ((dir = opendir(path.c_str())) != NULL)
    {
        while ((entryp = readdir(dir)))
        {
#endif
            if (!strcmp(__ENTRY_NAME(entryp), ".") || !strcmp(__ENTRY_NAME(entryp), ".."))
            {
                continue;
            }
            files.emplace_back(__ENTRY_NAME(entryp));
        }
#ifdef _MSC_VER
        _findclose(dir);
#else
        closedir(dir);
#endif
    }
    else
        return false;

    return true;
}

bool readDirectoryRecursively(std::string path, std::vector<std::string>& files)
{
#ifdef _MSC_VER
    intptr_t dir;
    const struct _finddata_t entryp;
#else
    DIR* dir;
    const struct dirent* entryp;
#endif

    struct stat st;

    if (!trimPathDelimiter(path).length())
        return false;

#ifdef _MSC_VER
    std::string findMask = path + std::filesystem::path::preferred_separator + "*.*";
    if ((dir = _findfirst(findMask.c_str(), &entryp)) != -1L)
    {
        while (_findnext(dir, &entryp) == 0)
        {
#else
    if ((dir = opendir(path.c_str())) != NULL)
    {
        while ((entryp = readdir(dir)))
        {
#endif
            if (!strcmp(__ENTRY_NAME(entryp), ".") || !strcmp(__ENTRY_NAME(entryp), ".."))
            {
                continue;
            }
            std::string full_file_name = path + std::filesystem::path::preferred_separator + __ENTRY_NAME(entryp);
#ifndef _MSC_VER
            if (::lstat(full_file_name.c_str(), &st))
#else
            if (::stat(full_file_name.c_str(), &st))
#endif
            {
                // DSYSUTL_ERROR("Failed to stat on " << full_file_name << " errno=" << errno);
                continue;
            }

            if (st.st_mode & S_IFDIR)
            {
                readDirectoryRecursively(full_file_name, files);
            }
            else
                files.emplace_back(full_file_name);
        }
#ifdef _MSC_VER
        _findclose(dir);
#else
        closedir(dir);
#endif
    }
    else
        return false;

    return true;
}

// convert dicom uid to safe file name
std::string encodeUidToFileName(std::string_view uid)
{
    size_t n = uid.length(), i;

    // most of uids do not require encoding
    for (i = 0; i < n; i++)
    {
        char c = uid[i];

        if (!((c >= '0' && c <= '9') || (c == '.') || (c == '_') || (c == '-') || (c == '~') || (c >= 'a' && c <= 'z')
                || (c >= 'A' && c <= 'Z')))
            break;
    }

    if (i == n)
        return std::string{ uid };

    static const char* hex = "0123456789ABCDEF";
    std::string s;

    s.reserve(n);

    if (i)
    {
        s.append(uid, 0, i);
    }

    for (; i < n; i++)
    {
        char c = uid[i];

        if ((c >= '0' && c <= '9') || (c == '.') || (c == '_') || (c == '-') || (c == '~') || (c >= 'a' && c <= 'z')
            || (c >= 'A' && c <= 'Z'))
        {
            s += c;
        }
        else
        {
            s += '%';
            s += hex[(c >> 4) & 0xf];
            s += hex[c & 0xf];
        }
    }

    return s;
}

// decode result of encodeUidToFileName to original uid
std::string decodeFileNameToUid(std::string_view name)
{
#define HEX2CHAR(a, b) \
    (((a >= 'A' ? ((a & 0xDF) - 'A' + 0x0a) : (a - '0')) << 4) | (b >= 'A' ? ((b & 0xDF) - 'A' + 0x0a) : (b - '0')))

    size_t n = name.length(), i;

    for (i = 0; i < n; i++)
    {
        char c = name[i];
        if (c == '%')
            break;
    }

    if (i == n)
        return std::string{ name };

    std::string s;
    s.reserve(n);

    if (i)
    {
        s.append(name, 0, i);
    }

    for (; i < n; i++)
    {
        char c = name[i];
        if (c == '%')
        {
            if ((n - i) >= 3)
            {
                c = static_cast<char>(HEX2CHAR(name[i + 1], name[i + 2]));
                i += 2;
            }
        }
        s += c;
    }
    return s;
}

}
}