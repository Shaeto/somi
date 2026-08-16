/*
  libzippp.h -- exported declarations.
  Copyright (C) 2013 Cédric Tabin

  This file is part of libzippp, a library that wraps libzip for manipulating easily
  ZIP files in C++.
  The author can be contacted on http://www.astorm.ch/blog/index.php?contact

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions
  are met:
  1. Redistributions of source code must retain the above copyright
     notice, this list of conditions and the following disclaimer.
  2. Redistributions in binary form must reproduce the above copyright
     notice, this list of conditions and the following disclaimer in
     the documentation and/or other materials provided with the
     distribution.
  3. The names of the authors may not be used to endorse or promote
     products derived from this software without specific prior
     written permission.

  THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS
  OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
  WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
  ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY
  DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
  DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
  GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
  IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
  OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
  IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#ifdef WIN32
// Disable compiler warning for strcpy
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <zip.h>
#include <somi/utils/zip/libzippp.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <zipconf.h>
#include <fstream>
#include <functional>
#include <new>
#include <string>
#include <vector>

struct zip;
struct zip_source;

using namespace libzippp;
using namespace std;

// flags to apply when reading original entries
#define LIBZIPPP_ORIGINAL_STATE_FLAGS ZIP_FL_UNCHANGED | ZIP_FL_ENC_RAW

#define NEW_CHAR_ARRAY(nb) new (std::nothrow) char[(nb)];

static libzippp_uint16 convertCompressionToLibzip(CompressionMethod comp)
{
    switch (comp)
    {
        case CompressionMethod::STORE:
            return ZIP_CM_STORE;
#ifdef ZIP_CM_BZIP2
        case CompressionMethod::BZIP2:
            return ZIP_CM_BZIP2;
#endif
        case CompressionMethod::DEFLATE:
            return ZIP_CM_DEFLATE;
#ifdef ZIP_CM_XZ
        case CompressionMethod::XZ:
            return ZIP_CM_XZ;
#endif
#ifdef ZIP_CM_ZSTD
        case CompressionMethod::ZSTD:
            return ZIP_CM_ZSTD;
#endif
        default:
            return static_cast<libzippp_uint16>(ZIP_CM_DEFAULT);
    }
}

static CompressionMethod convertCompressionFromLibzip(libzippp_uint16 comp)
{
    switch (comp)
    {
        case ZIP_CM_STORE:
            return CompressionMethod::STORE;
#ifdef ZIP_CM_BZIP2
        case ZIP_CM_BZIP2:
            return CompressionMethod::BZIP2;
#endif
        case ZIP_CM_DEFLATE:
            return CompressionMethod::DEFLATE;
#ifdef ZIP_CM_XZ
        case ZIP_CM_XZ:
            return CompressionMethod::XZ;
#endif
#ifdef ZIP_CM_ZSTD
        case ZIP_CM_ZSTD:
            return CompressionMethod::ZSTD;
#endif
        default:
            return CompressionMethod::DEFAULT;
    }
}

namespace Helper
{
static void callErrorHandlingCallbackFunc(
    const std::string& message, int zip_error_code, int system_error_code, ErrorHandlerCallback* callback)
{
    zip_error_t error;
    zip_error_init(&error);
    zip_error_set(&error, zip_error_code, system_error_code);
    std::string strerror(zip_error_strerror(&error));
    (*callback)(message, strerror, zip_error_code, system_error_code);
    zip_error_fini(&error);
}

static void callErrorHandlingCallback(zip* zipHandle, const std::string& msg, ErrorHandlerCallback* callback)
{
    if (zipHandle != nullptr)
    {
        const zip_error_t* error_code = zip_get_error(zipHandle);
        callErrorHandlingCallbackFunc(msg, error_code->zip_err, error_code->sys_err, callback);
    }
    else
    {
        callErrorHandlingCallbackFunc("", -1, -1, callback);
    }
}

static void callErrorHandlingCallback(zip_error_t* error, const std::string& msg, ErrorHandlerCallback* callback)
{
    int error_code_zip, error_code_system;
    error_code_zip = zip_error_code_zip(error);
    error_code_system = zip_error_code_system(error);
    callErrorHandlingCallbackFunc(msg, error_code_zip, error_code_system, callback);
}
}

static void defaultErrorHandler(
    const std::string& message, const std::string& strerror, int /*zip_error_code*/, int /*system_error_code*/)
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
    fprintf(stderr, message.c_str(), strerror.c_str());
#pragma GCC diagnostic pop
}

ZipEntry::ZipEntry(void)
: m_zipFile(nullptr)
, m_index(0)
, m_time(0)
, m_compressionMethod(static_cast<libzippp_uint16>(ZIP_CM_DEFAULT))
, m_compressionLevel(0)
, m_encryptionMethod(ZIP_EM_NONE)
, m_size(0)
, m_sizeComp(0)
, m_crc(0)
{
}

string ZipEntry::getComment(void) const
{
    return m_zipFile->getEntryComment(*this);
}

bool ZipEntry::setComment(const string& str) const
{
    return m_zipFile->setEntryComment(*this, str);
}

bool ZipEntry::setCompressionMethod(CompressionMethod compMethod)
{
    return m_zipFile->setEntryCompressionConfig(*this, compMethod, m_compressionLevel);
}

CompressionMethod ZipEntry::getCompressionMethod(void) const
{
    return convertCompressionFromLibzip(m_compressionMethod);
}

bool ZipEntry::setCompressionLevel(libzippp_uint32 level)
{
    return m_zipFile->setEntryCompressionConfig(*this, convertCompressionFromLibzip(m_compressionMethod), level);
}

string ZipEntry::readAsText(ZipArchive::State state, libzippp_uint64 rsize) const
{
    char* content = reinterpret_cast<char*>(m_zipFile->readEntry(*this, true, state, rsize));
    if (content == nullptr)
    {
        return string();
    }  // happen if the ZipArchive has been closed

    libzippp_uint64 maxSize = getSize();
    string str(content, (rsize == 0 || rsize > maxSize ? maxSize : rsize));
    delete[] content;
    return str;
}

void* ZipEntry::readAsBinary(ZipArchive::State state, libzippp_uint64 rsize) const
{
    return m_zipFile->readEntry(*this, false, state, rsize);
}

int ZipEntry::readContent(std::ostream& ofOutput, ZipArchive::State state, libzippp_uint64 chunksize) const
{
    return m_zipFile->readEntry(*this, ofOutput, state, chunksize);
}

ZipArchive::ZipArchive(const string& zipPath, const string& password, Encryption encryptionMethod)
: m_path(zipPath)
, m_zipHandle(nullptr)
, m_zipSource(nullptr)
, m_mode(NotOpen)
, m_password(password)
, m_progressPrecision(LIBZIPPP_DEFAULT_PROGRESSION_PRECISION)
, m_bufferData(nullptr)
, m_bufferLength(0)
, m_useArchiveCompressionMethod(false)
, m_compressionMethod(static_cast<libzippp_uint16>(ZIP_CM_DEFAULT))
, m_compressionLevel(0)
, m_errorHandlingCallback(defaultErrorHandler)
{
    switch (encryptionMethod)
    {
#ifdef LIBZIPPP_WITH_ENCRYPTION
        case Encryption::Aes128:
            this->encryptionMethod = ZIP_EM_AES_128;
            break;
        case Encryption::Aes192:
            this->encryptionMethod = ZIP_EM_AES_192;
            break;
        case Encryption::Aes256:
            this->encryptionMethod = ZIP_EM_AES_256;
            break;
        case Encryption::TradPkware:
            this->encryptionMethod = ZIP_EM_TRAD_PKWARE;
            break;
#endif
        case Encryption::None:
        default:
            this->m_encryptionMethod = ZIP_EM_NONE;
            break;
    }
}

ZipArchive::~ZipArchive(void)
{
    close(); /* discard ??? */

    // ensures all the values are clared
    m_zipHandle = nullptr;
    m_zipSource = nullptr;
    m_bufferData = nullptr;
    m_errorHandlingCallback = nullptr;
    m_listeners.clear();
}

void ZipArchive::free(ZipArchive* archive)
{
    delete archive;
}

ZipArchive* ZipArchive::fromBuffer(
    const void* data, libzippp_uint32 size, bool checkConsistency, const std::string& password, Encryption encryptionMethod)
{
    void* mutableData = const_cast<void*>(data);
    ZipArchive* za = new ZipArchive("", password, encryptionMethod);
    bool o = za->openBuffer(&mutableData, size, ZipArchive::ReadOnly, checkConsistency);
    if (!o)
    {
        delete za;
        za = nullptr;
    }
    return za;
}

ZipArchive* ZipArchive::fromWritableBuffer(void** data,
    libzippp_uint32 size,
    OpenMode mode,
    bool checkConsistency,
    const std::string& password,
    Encryption encryptionMethod)
{
    ZipArchive* za = new ZipArchive("", password, encryptionMethod);
    bool o = za->openBuffer(data, size, mode, checkConsistency);
    if (!o)
    {
        delete za;
        za = nullptr;
    }
    return za;
}

ZipArchive* ZipArchive::fromSource(
    zip_source* source, OpenMode om, bool checkConsistency, const std::string& password, Encryption encryptionMethod)
{
    ZipArchive* za = new ZipArchive("", password, encryptionMethod);
    bool o = za->openSource(source, om, checkConsistency);
    if (!o)
    {
        delete za;
        za = nullptr;
    }
    return za;
}

bool ZipArchive::openBuffer(void** buffer, libzippp_uint32 size, OpenMode om, bool checkConsistency)
{
    zip_error_t error;
    zip_error_init(&error);

    /* create source from buffer */
    zip_source* localZipSource = zip_source_buffer_create(*buffer, size, 0, &error);
    if (localZipSource == nullptr)
    {
        Helper::callErrorHandlingCallback(&error, "can't create zip source: %s\n", m_errorHandlingCallback);
        zip_error_fini(&error);
        return false;
    }

    bool open_ = openSource(localZipSource, om, checkConsistency);
    if (open_)
    {
        if (om == Write || om == New)
        {
            m_bufferData = buffer;
            m_bufferLength = size;

            // prevents libzip to delete the source when closing the ZipArchive
            zip_source_keep(localZipSource);
        }
    }
    else
    {
        zip_source_free(localZipSource);
        localZipSource = nullptr;
    }
    return open_;
}

bool ZipArchive::openSource(zip_source* source, OpenMode om, bool checkConsistency)
{
    int zipFlag = 0;
    if (om == ReadOnly)
    {
        zipFlag = 0;
    }
    else if (om == Write)
    {
        zipFlag = ZIP_CREATE;
    }
    else if (om == New)
    {
        zipFlag = ZIP_CREATE | ZIP_TRUNCATE;
    }
    else
    {
        return false;
    }
    if (checkConsistency)
    {
        zipFlag = zipFlag | ZIP_CHECKCONS;
    }

    zip_error_t error;
    zip_error_init(&error);

    /* open zip archive from source */
    m_zipHandle = zip_open_from_source(source, zipFlag, &error);
    if (m_zipHandle == nullptr)
    {
        Helper::callErrorHandlingCallback(&error, "can't open zip from source: %s\n", m_errorHandlingCallback);
        zip_error_fini(&error);
        return false;
    }
    zip_error_fini(&error);

    m_zipSource = source;

#ifdef LIBZIPPP_WITH_ENCRYPTION
    if (isEncrypted())
    {
        int result = zip_set_default_password(zipHandle, password.c_str());
        if (result != 0)
        {
            close();
            return false;
        }
    }
#endif

    m_mode = om;
    return true;
}

bool ZipArchive::open(OpenMode om, bool checkConsistency)
{
    if (isOpen())
    {
        return om == m_mode;
    }

    int zipFlag = 0;
    if (om == ReadOnly)
    {
        zipFlag = 0;
    }
    else if (om == Write)
    {
        zipFlag = ZIP_CREATE;
    }
    else if (om == New)
    {
        zipFlag = ZIP_CREATE | ZIP_TRUNCATE;
    }
    else
    {
        return false;
    }

    if (checkConsistency)
    {
        zipFlag = zipFlag | ZIP_CHECKCONS;
    }

    int errorFlag = 0;
    m_zipHandle = zip_open(m_path.c_str(), zipFlag, &errorFlag);

    // error during opening of the file
    if (errorFlag != ZIP_ER_OK)
    {
        zip_error_t error;
        zip_error_init_with_code(&error, errorFlag);
        Helper::callErrorHandlingCallback(&error, "unable to open archive: %s\n", m_errorHandlingCallback);
        zip_error_fini(&error);

        m_zipHandle = nullptr;
        return false;
    }

    if (m_zipHandle != nullptr)
    {
#ifdef LIBZIPPP_WITH_ENCRYPTION
        if (isEncrypted())
        {
            int result = zip_set_default_password(zipHandle, password.c_str());
            if (result != 0)
            {
                close();
                return false;
            }
        }
#endif

        m_mode = om;
        return true;
    }

    return false;
}

void progress_callback(zip* /*archive*/, double progression, void* ud)
{
    const ZipArchive* za = static_cast<ZipArchive*>(ud);
    vector<ZipProgressListener*> listeners = za->getProgressListeners();
    for (vector<ZipProgressListener*>::const_iterator it = listeners.begin(); it != listeners.end(); ++it)
    {
        ZipProgressListener* listener = *it;
        listener->progression(progression);
    }
}

int progress_cancel_callback(zip* /*archive*/, void* ud)
{
    const ZipArchive* za = static_cast<ZipArchive*>(ud);
    vector<ZipProgressListener*> listeners = za->getProgressListeners();
    for (vector<ZipProgressListener*>::const_iterator it = listeners.begin(); it != listeners.end(); ++it)
    {
        ZipProgressListener* listener = *it;
        if (listener->cancel())
            return 1;
    }
    return 0;
}

int ZipArchive::close(void)
{
    if (isOpen())
    {
        // do not handle zipSource at all because it will be deleted by libzip
        // directly when not necessary anymore

        if (!m_listeners.empty())
        {
            zip_register_progress_callback_with_state(m_zipHandle, m_progressPrecision, progress_callback, nullptr, this);
            zip_register_cancel_callback_with_state(m_zipHandle, progress_cancel_callback, nullptr, this);
        }

        // avoid to reset the progress when unzipping
        if (m_mode != ReadOnly)
        {
            progress_callback(m_zipHandle, 0, this);  // enforce the first progression call to be zero
        }

        int result = zip_close(m_zipHandle);
        if (result != 0)
        {
            Helper::callErrorHandlingCallback(m_zipHandle, "unable to close archive: %s\n", m_errorHandlingCallback);
            return LIBZIPPP_ERROR_HANDLE_FAILURE;
        }

        m_zipHandle = nullptr;
        progress_callback(m_zipHandle, 1, this);  // enforce the last progression call to be one

        // push back the changes in the buffer
        int res_code = LIBZIPPP_OK;
        if (m_bufferData != nullptr && (m_mode == New || m_mode == Write))
        {
            int srcOpen = zip_source_open(m_zipSource);
            if (srcOpen == 0)
            {
                void* sourceBuffer = *m_bufferData;
                void* tempBuffer = sourceBuffer;
                zip_uint64_t increment = 1024;
                zip_uint64_t tempBufferSize = m_bufferLength;
                zip_int64_t read = zip_source_read(m_zipSource, tempBuffer, tempBufferSize);
                zip_uint64_t totalRead = 0;
                while (read > 0)
                {
                    totalRead += static_cast<zip_uint64_t>(read);
                    tempBufferSize -= static_cast<zip_uint64_t>(read);
                    if (tempBufferSize == 0)
                    {
                        zip_uint64_t newLength = m_bufferLength + increment;
                        sourceBuffer = realloc(sourceBuffer, newLength * sizeof(char));
                        if (sourceBuffer == nullptr)
                        {
                            Helper::callErrorHandlingCallback(
                                m_zipHandle, "can't read back from source: unable to extend buffer\n", m_errorHandlingCallback);
                            return LIBZIPPP_ERROR_MEMORY_ALLOCATION;
                        }

                        tempBuffer = static_cast<char*>(sourceBuffer) + m_bufferLength;
                        tempBufferSize = increment;
                        m_bufferLength = newLength;
                    }
                    else
                    {
                        tempBuffer = static_cast<char*>(tempBuffer) + read;
                    }
                    read = zip_source_read(m_zipSource, tempBuffer, tempBufferSize);
                }

                zip_source_close(m_zipSource);

                *m_bufferData = sourceBuffer;
                m_bufferLength = totalRead;
            }
            else
            {
                Helper::callErrorHandlingCallback(static_cast<zip*>(nullptr),
                    "can't read back from source: changes were not pushed in the buffer\n",
                    m_errorHandlingCallback);
                res_code = LIBZIPPP_ERROR_HANDLE_FAILURE;
            }

            zip_source_free(m_zipSource);
            m_zipSource = nullptr;
        }

        m_mode = NotOpen;
        return res_code;
    }

    return LIBZIPPP_OK;
}

void ZipArchive::discard(void)
{
    if (isOpen())
    {
        zip_discard(m_zipHandle);
        m_zipHandle = nullptr;

        if (m_bufferData != nullptr && (m_mode == New || m_mode == Write))
        {
            zip_source_free(m_zipSource);
            m_zipSource = nullptr;
        }

        m_mode = NotOpen;
    }
}

bool ZipArchive::unlink(void)
{
    if (isOpen())
    {
        discard();
    }
    int result = remove(m_path.c_str());
    return result == 0;
}

string ZipArchive::getComment(State state) const
{
    if (!isOpen())
    {
        return string();
    }

    zip_flags_t flag = 0;
    if (state == Original)
    {
        flag = LIBZIPPP_ORIGINAL_STATE_FLAGS;
    }
    else
    {
        flag = ZIP_FL_ENC_GUESS;
    }

    int length = 0;
    const char* comment = zip_get_archive_comment(m_zipHandle, &length, flag);
    if (comment == nullptr)
    {
        return string();
    }
    return string(comment, static_cast<size_t>(length));
}

bool ZipArchive::setComment(const string& comment) const
{
    if (!isOpen())
    {
        return false;
    }
    if (m_mode == ReadOnly)
    {
        return false;
    }

    string::size_type size = comment.size();
    const char* data = comment.c_str();
    int result = zip_set_archive_comment(m_zipHandle, data, static_cast<zip_uint16_t>(size));
    return result == 0;
}

bool ZipArchive::setEntryCompressionConfig(ZipEntry& entry, CompressionMethod compMethod, libzippp_uint32 level) const
{
    if (!isOpen())
    {
        return false;
    }
    if (entry.m_zipFile != this)
    {
        return false;
    }
    if (m_mode == ReadOnly)
    {
        return false;
    }
    const libzippp_uint16 comp_libzip = convertCompressionToLibzip(compMethod);

    bool success = zip_set_file_compression(m_zipHandle, entry.m_index, comp_libzip, level) == 0;
    if (success)
    {
        entry.m_compressionMethod = comp_libzip;
        entry.m_compressionLevel = level;
    }
    return success;
}

libzippp_int64 ZipArchive::getNbEntries(State state) const
{
    if (!isOpen())
    {
        return LIBZIPPP_ERROR_NOT_OPEN;
    }

    zip_flags_t flag = state == Original ? LIBZIPPP_ORIGINAL_STATE_FLAGS : 0;
    return zip_get_num_entries(m_zipHandle, flag);
}

ZipEntry ZipArchive::createEntry(const struct zip_stat* stat) const
{
    string name(stat->name);
    libzippp_uint64 index = stat->index;
    libzippp_uint64 size = stat->size;
    libzippp_uint16 compMethod;
    if (m_useArchiveCompressionMethod)
    {
        compMethod = this->m_compressionMethod;
    }
    else
    {
        compMethod = stat->comp_method;
    }
    libzippp_uint16 encMethod = stat->encryption_method;
    libzippp_uint64 sizeComp = stat->comp_size;
    int crc = static_cast<int>(stat->crc);
    time_t time = stat->mtime;

    return ZipEntry(this, name, index, time, compMethod, m_compressionLevel, encMethod, size, sizeComp, crc);
}

vector<ZipEntry> ZipArchive::getEntries(State state) const
{
    if (!isOpen())
    {
        return vector<ZipEntry>();
    }

    struct zip_stat stat;
    zip_stat_init(&stat);

    vector<ZipEntry> entries;
    zip_flags_t flag = state == Original ? LIBZIPPP_ORIGINAL_STATE_FLAGS : ZIP_FL_ENC_GUESS;
    libzippp_int64 nbEntries = getNbEntries(state);
    for (libzippp_int64 i = 0; i < nbEntries; ++i)
    {
        int result = zip_stat_index(m_zipHandle, static_cast<zip_uint64_t>(i), flag, &stat);
        if (result == 0)
        {
            ZipEntry entry = createEntry(&stat);
            entries.push_back(entry);
        }
        else
        {
            // TODO handle read error => crash ?
        }
    }
    return entries;
}

bool ZipArchive::hasEntry(const string& name, bool excludeDirectories, bool caseSensitive, State state) const
{
    if (!isOpen())
    {
        return false;
    }

    zip_flags_t flags = 0;
    if (excludeDirectories)
    {
        flags = ZIP_FL_NODIR;
    }
    if (!caseSensitive)
    {
        flags = flags | ZIP_FL_NOCASE;
    }
    if (state == Original)
    {
        flags = flags | LIBZIPPP_ORIGINAL_STATE_FLAGS;
    }
    else
    {
        flags = flags | ZIP_FL_ENC_GUESS;
    }

    libzippp_int64 index = zip_name_locate(m_zipHandle, name.c_str(), flags);
    return index >= 0;
}

ZipEntry ZipArchive::getEntry(const string& name, bool excludeDirectories, bool caseSensitive, State state) const
{
    if (isOpen())
    {
        zip_flags_t flags = 0;
        if (excludeDirectories)
        {
            flags = ZIP_FL_NODIR;
        }
        if (!caseSensitive)
        {
            flags = flags | ZIP_FL_NOCASE;
        }
        if (state == Original)
        {
            flags = flags | LIBZIPPP_ORIGINAL_STATE_FLAGS;
        }
        else
        {
            flags = flags | ZIP_FL_ENC_GUESS;
        }

        libzippp_int64 index = zip_name_locate(m_zipHandle, name.c_str(), flags);
        if (index >= 0)
        {
            return getEntry(index);
        }
        else
        {
            // name not found
        }
    }
    return ZipEntry();
}

ZipEntry ZipArchive::getEntry(libzippp_int64 index, State state) const
{
    if (isOpen())
    {
        struct zip_stat stat;
        zip_stat_init(&stat);
        zip_flags_t flag = state == Original ? LIBZIPPP_ORIGINAL_STATE_FLAGS : ZIP_FL_ENC_GUESS;
        int result = zip_stat_index(m_zipHandle, static_cast<zip_uint64_t>(index), flag, &stat);
        if (result == 0)
        {
            return createEntry(&stat);
        }
        else
        {
            // index not found / invalid index
        }
    }
    return ZipEntry();
}

string ZipArchive::getEntryComment(const ZipEntry& entry, State state) const
{
    if (!isOpen())
    {
        return string();
    }
    if (entry.m_zipFile != this)
    {
        return string();
    }

    zip_flags_t flag = 0;
    if (state == Original)
    {
        flag = LIBZIPPP_ORIGINAL_STATE_FLAGS;
    }
    else
    {
        flag = ZIP_FL_ENC_GUESS;
    }

    unsigned int clen;
    const char* com = zip_file_get_comment(m_zipHandle, entry.getIndex(), &clen, flag);
    string comment = com == nullptr ? string() : string(com, clen);
    return comment;
}

bool ZipArchive::setEntryComment(const ZipEntry& entry, const string& comment) const
{
    if (!isOpen())
    {
        return false;
    }
    if (entry.m_zipFile != this)
    {
        return false;
    }

    bool result
        = zip_file_set_comment(
              m_zipHandle, entry.getIndex(), comment.c_str(), static_cast<zip_uint16_t>(comment.size()), ZIP_FL_ENC_GUESS)
        != 0;
    return result == 0;
}

void* ZipArchive::readEntry(const ZipEntry& zipEntry, bool asText, State state, libzippp_uint64 size) const
{
    if (!isOpen())
    {
        return nullptr;
    }
    if (zipEntry.m_zipFile != this)
    {
        return nullptr;
    }

    zip_flags_t flag = state == Original ? LIBZIPPP_ORIGINAL_STATE_FLAGS : ZIP_FL_ENC_GUESS;
    struct zip_file* zipFile = zip_fopen_index(m_zipHandle, zipEntry.getIndex(), flag);
    if (zipFile)
    {
        libzippp_uint64 maxSize = zipEntry.getSize();
        libzippp_uint64 uisize = size == 0 || size > maxSize ? maxSize : size;

        char* data = NEW_CHAR_ARRAY(uisize + (asText ? 1 : 0)) if (!data)
        {  // allocation error
            zip_fclose(zipFile);
            return nullptr;
        }

        libzippp_int64 result = zip_fread(zipFile, data, uisize);
        zip_fclose(zipFile);

        // avoid buffer copy
        if (asText)
        {
            data[uisize] = '\0';
        }

        libzippp_int64 isize = static_cast<libzippp_int64>(uisize);
        if (result == isize)
        {
            return data;
        }
        else
        {  // unexpected number of bytes read => crash ?
            delete[] data;
        }
    }
    else
    {
        // unable to read the entry => crash ?
    }

    return nullptr;
}

void* ZipArchive::readEntry(const string& zipEntry, bool asText, State state, libzippp_uint64 size) const
{
    ZipEntry entry = getEntry(zipEntry);
    if (entry.isNull())
    {
        return nullptr;
    }
    return readEntry(entry, asText, state, size);
}

int ZipArchive::deleteEntry(const ZipEntry& entry) const
{
    if (!isOpen())
    {
        return LIBZIPPP_ERROR_NOT_OPEN;
    }
    if (entry.m_zipFile != this)
    {
        return LIBZIPPP_ERROR_INVALID_ENTRY;
    }
    if (m_mode == ReadOnly)
    {
        return LIBZIPPP_ERROR_NOT_ALLOWED;
    }  // deletion not allowed

    if (entry.isFile())
    {
        int result = zip_delete(m_zipHandle, entry.getIndex());
        if (result == 0)
        {
            return 1;
        }
        return LIBZIPPP_ERROR_UNKNOWN;  // unable to delete the entry
    }
    else
    {
        int counter = 0;
        vector<ZipEntry> allEntries = getEntries();
        vector<ZipEntry>::const_iterator eit;
        for (eit = allEntries.begin(); eit != allEntries.end(); ++eit)
        {
            ZipEntry ze = *eit;
            string::size_type startPosition = ze.getName().find(entry.getName());
            if (startPosition == 0)
            {
                int result = zip_delete(m_zipHandle, ze.getIndex());
                if (result == 0)
                {
                    ++counter;
                }
                else
                {
                    return LIBZIPPP_ERROR_UNKNOWN;
                }  // unable to remove the current entry
            }
        }
        return counter;
    }
}

int ZipArchive::deleteEntry(const string& entry) const
{
    ZipEntry entry_ = getEntry(entry);
    if (entry_.isNull())
    {
        return LIBZIPPP_ERROR_INVALID_PARAMETER;
    }
    return deleteEntry(entry_);
}

int ZipArchive::renameEntry(const ZipEntry& entry, const string& newName) const
{
    if (!isOpen())
    {
        return LIBZIPPP_ERROR_NOT_OPEN;
    }
    if (entry.m_zipFile != this)
    {
        return LIBZIPPP_ERROR_INVALID_ENTRY;
    }
    if (m_mode == ReadOnly)
    {
        return LIBZIPPP_ERROR_NOT_ALLOWED;
    }  // renaming not allowed
    if (newName.length() == 0)
    {
        return LIBZIPPP_ERROR_INVALID_PARAMETER;
    }
    if (newName == entry.getName())
    {
        return LIBZIPPP_ERROR_INVALID_PARAMETER;
    }

    if (entry.isFile())
    {
        if (LIBZIPPP_ENTRY_IS_DIRECTORY(newName))
        {
            return LIBZIPPP_ERROR_INVALID_PARAMETER;
        }  // invalid new name

        string::size_type lastSlash = newName.rfind(LIBZIPPP_ENTRY_PATH_SEPARATOR);
        if (lastSlash != 1)
        {
            bool dadded = addEntry(newName.substr(0, lastSlash + 1));
            if (!dadded)
            {
                return LIBZIPPP_ERROR_UNKNOWN;
            }  // the hierarchy hasn't been created
        }

        int result = zip_file_rename(m_zipHandle, entry.getIndex(), newName.c_str(), ZIP_FL_ENC_GUESS);
        if (result == 0)
        {
            return 1;
        }
        return LIBZIPPP_ERROR_UNKNOWN;  // renaming was not possible (entry already exists ?)
    }
    else
    {
        if (!LIBZIPPP_ENTRY_IS_DIRECTORY(newName))
        {
            return LIBZIPPP_ERROR_INVALID_PARAMETER;
        }  // invalid new name

        string::size_type parentSlash = newName.rfind(LIBZIPPP_ENTRY_PATH_SEPARATOR, newName.length() - 2);
        if (parentSlash != string::npos)
        {  // updates the dir hierarchy
            string parent = newName.substr(0, parentSlash + 1);
            bool dadded = addEntry(parent);
            if (!dadded)
            {
                return LIBZIPPP_ERROR_UNKNOWN;
            }
        }

        int counter = 0;
        string originalName = entry.getName();
        vector<ZipEntry> allEntries = getEntries();
        vector<ZipEntry>::const_iterator eit;
        for (eit = allEntries.begin(); eit != allEntries.end(); ++eit)
        {
            ZipEntry ze = *eit;
            string currentName = ze.getName();

            string::size_type startPosition = currentName.find(originalName);
            if (startPosition == 0)
            {
                if (currentName == originalName)
                {
                    int result = zip_file_rename(m_zipHandle, entry.getIndex(), newName.c_str(), ZIP_FL_ENC_GUESS);
                    if (result == 0)
                    {
                        ++counter;
                    }
                    else
                    {
                        return LIBZIPPP_ERROR_UNKNOWN;
                    }  // unable to rename the folder
                }
                else
                {
                    string targetName = currentName.replace(0, originalName.length(), newName);
                    int result = zip_file_rename(m_zipHandle, ze.getIndex(), targetName.c_str(), ZIP_FL_ENC_GUESS);
                    if (result == 0)
                    {
                        ++counter;
                    }
                    else
                    {
                        return LIBZIPPP_ERROR_UNKNOWN;
                    }  // unable to rename a sub-entry
                }
            }
            else
            {
                // file not affected by the renaming
            }
        }

        /*
         * Special case for moving a directory a/x to a/x/y to avoid to lose
         * the a/x path in the archive.
         */
        bool newNameIsInsideCurrent = (newName.find(entry.getName()) == 0);
        if (newNameIsInsideCurrent)
        {
            bool dadded = addEntry(newName);
            if (!dadded)
            {
                return LIBZIPPP_ERROR_UNKNOWN;
            }
        }

        return counter;
    }
}

int ZipArchive::renameEntry(const string& entry, const string& newName) const
{
    ZipEntry entry_ = getEntry(entry);
    if (entry_.isNull())
    {
        return LIBZIPPP_ERROR_INVALID_PARAMETER;
    }
    return renameEntry(entry_, newName);
}

bool ZipArchive::addFile(const string& entryName, const string& file) const
{
    if (!isOpen())
    {
        return false;
    }
    if (m_mode == ReadOnly)
    {
        return false;
    }  // adding not allowed
    if (LIBZIPPP_ENTRY_IS_DIRECTORY(entryName))
    {
        return false;
    }

    string::size_type lastSlash = entryName.rfind(LIBZIPPP_ENTRY_PATH_SEPARATOR);
    if (lastSlash != string::npos)
    {  // creates the needed parent directories
        string dirEntry = entryName.substr(0, lastSlash + 1);
        bool dadded = addEntry(dirEntry);
        if (!dadded)
        {
            return false;
        }
    }

    const char* filepath = file.c_str();
    zip_source* source = zip_source_file(m_zipHandle, filepath, 0, -1);
    if (source != nullptr)
    {
        libzippp_int64 result = zip_file_add(m_zipHandle, entryName.c_str(), source, ZIP_FL_OVERWRITE);
        if (result >= 0)
        {
            zip_file_set_mtime(m_zipHandle, static_cast<zip_uint64_t>(result), time(nullptr), 0);
            if (m_useArchiveCompressionMethod)
            {
                zip_set_file_compression(m_zipHandle, static_cast<zip_uint64_t>(result), m_compressionMethod, 0);
            }
#ifdef LIBZIPPP_WITH_ENCRYPTION
            if (isEncrypted())
            {
                if (zip_file_set_encryption(m_zipHandle, static_cast<zip_uint64_t>(result), m_encryptionMethod, nullptr) != 0)
                {  // unable to encrypt
                    zip_source_free(source);
                }
                else
                {
                    return true;
                }
            }
            else
            {
                return true;
            }
#else
            return true;
#endif
        }
        else
        {
            // unable to add the file
            zip_source_free(source);
        }
    }
    else
    {
        // unable to create the zip_source
    }
    return false;
}

bool ZipArchive::addData(const string& entryName, const void* data, libzippp_uint64 length, bool freeData) const
{
    if (!isOpen())
    {
        return false;
    }
    if (m_mode == ReadOnly)
    {
        return false;
    }  // adding not allowed
    if (LIBZIPPP_ENTRY_IS_DIRECTORY(entryName))
    {
        return false;
    }

    string::size_type lastSlash = entryName.rfind(LIBZIPPP_ENTRY_PATH_SEPARATOR);
    if (lastSlash != string::npos)
    {  // creates the needed parent directories
        string dirEntry = entryName.substr(0, lastSlash + 1);
        bool dadded = addEntry(dirEntry);
        if (!dadded)
        {
            return false;
        }
    }

    zip_source* source = zip_source_buffer(m_zipHandle, data, length, freeData);
    if (source != nullptr)
    {
        libzippp_int64 result = zip_file_add(m_zipHandle, entryName.c_str(), source, ZIP_FL_OVERWRITE);
        if (result >= 0)
        {
            zip_file_set_mtime(m_zipHandle, static_cast<zip_uint64_t>(result), time(nullptr), 0);
            if (m_useArchiveCompressionMethod)
            {
                zip_set_file_compression(m_zipHandle, static_cast<zip_uint64_t>(result), m_compressionMethod, 0);
            }
#ifdef LIBZIPPP_WITH_ENCRYPTION
            if (isEncrypted())
            {
                if (zip_file_set_encryption(m_zipHandle, static_cast<zip_uint64_t>(result), m_encryptionMethod, nullptr) != 0)
                {  // unable to encrypt
                    zip_source_free(source);
                }
                else
                {
                    return true;
                }
            }
            else
            {
                return true;
            }
#else
            return true;
#endif
        }
        else
        {
            // unable to add the file
            zip_source_free(source);
        }
    }
    else
    {
        // unable to create the zip_source
    }
    return false;
}

bool ZipArchive::addEntry(const string& entryName) const
{
    if (!isOpen())
    {
        return false;
    }
    if (m_mode == ReadOnly)
    {
        return false;
    }  // adding not allowed
    if (!LIBZIPPP_ENTRY_IS_DIRECTORY(entryName))
    {
        return false;
    }

    string::size_type nextSlash = entryName.find(LIBZIPPP_ENTRY_PATH_SEPARATOR);
    while (nextSlash != string::npos)
    {
        string pathToCreate = entryName.substr(0, nextSlash + 1);
        if (!hasEntry(pathToCreate))
        {
            libzippp_int64 result = zip_dir_add(m_zipHandle, pathToCreate.c_str(), ZIP_FL_ENC_GUESS);
            if (result == -1)
            {
                return false;
            }
        }
        nextSlash = entryName.find(LIBZIPPP_ENTRY_PATH_SEPARATOR, nextSlash + 1);
    }

    return true;
}

void ZipArchive::removeProgressListener(const ZipProgressListener* listener)
{
    for (vector<ZipProgressListener*>::const_iterator it = m_listeners.begin(); it != m_listeners.end(); ++it)
    {
        const ZipProgressListener* l = *it;
        if (l == listener)
        {
            m_listeners.erase(it);
            break;
        }
    }
}

void ZipArchive::setCompressionMethod(CompressionMethod comp)
{
    m_useArchiveCompressionMethod = comp != CompressionMethod::DEFAULT;
    m_compressionMethod = convertCompressionToLibzip(comp);
}

CompressionMethod ZipArchive::getCompressionMethod(void) const
{
    return convertCompressionFromLibzip(m_compressionMethod);
}

int ZipArchive::readEntry(const ZipEntry& zipEntry, std::ostream& ofOutput, State state, libzippp_uint64 chunksize) const
{
    if (!ofOutput)
    {
        return LIBZIPPP_ERROR_INVALID_PARAMETER;
    }
    std::function<bool(const void*, libzippp_uint64)> writeFunc = [&ofOutput](const void* data, libzippp_uint64 size)
    {
        ofOutput.write(reinterpret_cast<const char*>(data), static_cast<streamsize>(size));
        return bool(ofOutput);
    };
    return readEntry(zipEntry, writeFunc, state, chunksize);
}

int ZipArchive::readEntry(const ZipEntry& zipEntry,
    std::function<bool(const void*, libzippp_uint64)> writeFunc,
    State state,
    libzippp_uint64 chunksize) const
{
    if (!isOpen())
    {
        return LIBZIPPP_ERROR_NOT_OPEN;
    }
    if (zipEntry.m_zipFile != this)
    {
        return LIBZIPPP_ERROR_INVALID_ENTRY;
    }

    int iRes = LIBZIPPP_OK;
    zip_flags_t flag = state == Original ? LIBZIPPP_ORIGINAL_STATE_FLAGS : ZIP_FL_ENC_GUESS;
    struct zip_file* zipFile = zip_fopen_index(m_zipHandle, zipEntry.getIndex(), flag);
    if (zipFile)
    {
        libzippp_uint64 maxSize = zipEntry.getSize();
        if (!chunksize)
        {
            chunksize = LIBZIPPP_DEFAULT_CHUNK_SIZE;
        }  // use the default chunk size (512K) if not specified by the user

        if (maxSize < chunksize)
        {
            char* data = NEW_CHAR_ARRAY(maxSize) if (data != nullptr)
            {
                libzippp_int64 result = zip_fread(zipFile, data, maxSize);
                if (result >= 0)
                {
                    if (result != static_cast<libzippp_int64>(maxSize))
                    {
                        iRes = LIBZIPPP_ERROR_OWRITE_INDEX_FAILURE;
                    }
                    else if (!writeFunc(data, maxSize))
                    {
                        iRes = LIBZIPPP_ERROR_OWRITE_FAILURE;
                    }
                }
                else
                {
                    iRes = LIBZIPPP_ERROR_FREAD_FAILURE;
                }
                delete[] data;
            }
            else
            {
                iRes = LIBZIPPP_ERROR_MEMORY_ALLOCATION;
            }
        }
        else
        {
            libzippp_uint64 uWrittenBytes = 0;
            libzippp_int64 result;
            char* data = NEW_CHAR_ARRAY(chunksize);
            if (data != nullptr)
            {
                string::size_type nbChunks = maxSize / chunksize;
                for (libzippp_uint32 uiChunk = 0; uiChunk < nbChunks; ++uiChunk)
                {
                    result = zip_fread(zipFile, data, chunksize);
                    if (result >= 0)
                    {
                        if (result != static_cast<libzippp_int64>(chunksize))
                        {
                            iRes = LIBZIPPP_ERROR_OWRITE_INDEX_FAILURE;
                            break;
                        }
                        else
                        {
                            if (!writeFunc(data, chunksize))
                            {
                                iRes = LIBZIPPP_ERROR_OWRITE_FAILURE;
                                break;
                            }
                            uWrittenBytes += static_cast<libzippp_uint64>(result);
                        }
                    }
                    else
                    {
                        iRes = LIBZIPPP_ERROR_FREAD_FAILURE;
                        break;
                    }
                }
                delete[] data;
            }
            else
            {
                iRes = LIBZIPPP_ERROR_MEMORY_ALLOCATION;
            }

            libzippp_uint64 leftOver = maxSize % chunksize;
            if (iRes == 0 && leftOver > 0)
            {
                data = NEW_CHAR_ARRAY(leftOver);
                if (data != nullptr)
                {
                    result = zip_fread(zipFile, data, leftOver);
                    if (result >= 0)
                    {
                        if (result != static_cast<libzippp_int64>(leftOver))
                        {
                            iRes = LIBZIPPP_ERROR_OWRITE_INDEX_FAILURE;
                        }
                        else
                        {
                            if (!writeFunc(data, leftOver))
                            {
                                iRes = LIBZIPPP_ERROR_OWRITE_FAILURE;
                            }
                            else
                            {
                                uWrittenBytes += static_cast<libzippp_uint64>(result);
                                if (uWrittenBytes != maxSize)
                                {
                                    iRes = LIBZIPPP_ERROR_UNKNOWN;  // shouldn't occur but let's be careful
                                }
                            }
                        }
                    }
                    else
                    {
                        iRes = LIBZIPPP_ERROR_FREAD_FAILURE;
                    }
                }
                else
                {
                    iRes = LIBZIPPP_ERROR_MEMORY_ALLOCATION;
                }
                delete[] data;
            }
        }
        zip_fclose(zipFile);
    }
    else
    {
        iRes = LIBZIPPP_ERROR_FOPEN_FAILURE;
    }
    return iRes;
}
