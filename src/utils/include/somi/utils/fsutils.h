/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef NSSOMI_FSUTILS_H
#define NSSOMI_FSUTILS_H

#include <cstdint>
#include <string>
#include <vector>

namespace somi
{

namespace fsutil
{

// класс безопасной модификации файла (через создание .bak версии и перемещение)
class SomiSafeFile
{
public:
    SomiSafeFile(std::string file_name);
    virtual ~SomiSafeFile();

    const std::string& getWorkFileName() const;

    bool begin();
    bool cancel();
    bool commit();

protected:
private:
    // destination file name
    std::string m_file_name;
    // temporary file name
    std::string m_tmp_file;
    bool m_changing;
};

class SomiAutoDeleteFile
{
public:
    SomiAutoDeleteFile(const SomiAutoDeleteFile&) = delete;

    SomiAutoDeleteFile(const std::string& file_name, const char* mode = NULL);

    virtual ~SomiAutoDeleteFile();

    SomiAutoDeleteFile& operator=(const SomiAutoDeleteFile&) = delete;

    bool is_ok() const
    {
        return m_f != NULL;
    }

    operator FILE*() const
    {
        return m_f;
    }

protected:
private:
    std::string m_file_name;
    FILE* m_f;
};


std::string getSafeFileName(const std::string& name);

bool getDiskSizeInfo(const std::string& path, uint64_t* total_bytes, uint64_t* bytes_free);

// generate temporary file name and append it to the path if it provided
std::string getTempFileName(std::string path);

// get file extension
std::string extractFileExt(const std::string& file);
std::string extractFileName(const std::string& file, bool removePath = true);

// read list of files in provided path, resulting array contains relative files names
bool readDirectory(std::string path, std::vector<std::string>& files, bool append = false);

// read list of files recursively, resulting array contains full files paths
bool readDirectoryRecursively(std::string path, std::vector<std::string>& files);

// make directory with reasonable permissions for OS
bool makeDirectory(std::string path);

// remove directory recursively
bool removeDirectory(std::string path, unsigned int* count = NULL, uint64_t* size = NULL);

// remove file or directory recursively, can follow and remove symbolic links
bool removeFileDir(std::string path, bool followSymLink = false);

// get file/directory modification timestamp
bool getFileMTime(std::string path, time_t& mtime);

// get file/directory modification timestamp with milliseconds precision
bool getFileMTimeMillis(std::string path, uint64_t& mtime_ms);

// get file size in bytes, can follow symbolic links
bool getFileSize(std::string path, uint64_t* size = NULL, bool followSymLink = false);

// copy file
// use hard linking if useLink is true
// resolve sym link of the source file if followSrcSymLink is true
bool copyFile(std::string src, std::string dst, bool useLink = false, bool followSrcSymLink = false);

// _type = 0 - any path, 1 - only file, 2 - only dir
bool pathExists(std::string path, int _type = 0);

// add path separator at end of the string if it missing (in place)
std::string& addPathDelimiter(std::string& path);

// remove path separator from end of the string (in place)
std::string& trimPathDelimiter(std::string& path);

// remove last name from the path (in place)
std::string& trimLastPathName(std::string& path);

// construct and return new string containing full path to element
// add path separator if it required
std::string addElementToFilePath(const std::string& path, const std::string& element);

// convert dicom uid to safe file name using RFC3986
std::string encodeUidToFileName(std::string_view uid);

// decode result of encodeUidToFileName to original uid
std::string decodeFileNameToUid(std::string_view name);

}
}
#endif