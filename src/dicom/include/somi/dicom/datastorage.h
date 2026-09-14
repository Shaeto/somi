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

#ifndef NSSOMI_DATA_STORAGE_H
#define NSSOMI_DATA_STORAGE_H

#include <somi/dicom/error.h>
#include <somi/utils/list.h>
#include <somi/net/address.h>
#include <somi/logfactory.h>

#include <curl/curl.h>

#include <string>
#include <fstream>
#include <unordered_map>
#include <memory>

/// @brief Data storage interface.
class SomiDataStorage : public SomiLogger
{
public:
    enum class Mode
    {
        /// @brief Read-only mode.
        Read,

        /// @brief Read-Write mode.
        Write,

        /// @brief Truncate and Write mode.
        Truncate
    };

    SomiDataStorage(const SomiLogger& logger, const std::string& workPath);

    /**
     * Check if the target url is available.
     * @param url Target URL (path) where the data must be stored.
     *            Currently supported: file://
     * @return OFCondition object.
     */
    virtual OFCondition check(const somi::net::Address& url) = 0;

    /**
     * Get the storage path.
     */
    virtual const std::string getStoragePath() const = 0;

    /**
     * Open this storage for I/O.
     * @param path Internal path where the container data must be stored.
     * @param file_name Internal file name in storage. Can include an optional path part too.
     * @param mode Open mode.
     * @return OFCondition object.
     */
    virtual OFCondition open(const std::string& path, const std::string& file_name, Mode mode) = 0;

    /**
     * Check if the storage is open.
     */
    virtual bool isOpen() = 0;

    /**
     * Write data to the storage.
     * @param file_offset Internal offset in the file pointed by file_name.
     * @param data Pointer to the data which must be saved.
     * @param size Size of data to be saved.
     */
    virtual OFCondition write(size_t file_offset, const uint8_t* data, size_t size) = 0;

    /**
     * Read data from the storage.
     * @param file_offset Internal offset in the file pointed by internal_path.
     * @param data Pointer to a buffer for reading data.
     * @param size Size of data to read. After the function returns, this will contain the actual size of data read.
     */
    virtual OFCondition read(size_t file_offset, uint8_t* data, size_t& size) = 0;

    /**
     * Get the size of the file.
     * @param size Size of the file.
     * @return OFCondition object. If the file does not exist, the size will be 0.
     */
    virtual OFCondition size(uint64_t& size) = 0;

    /**
     * Check if the file exists.
     * @param path Internal path where the container data must be stored.
     * @param file_name Internal file name in storage. Can include an optional path part too.
     * @return OFCondition object.
     */
    virtual OFCondition exists(const std::string& path, const std::string& file_name) = 0;

    /**
     * Close the storage.
     * @return OFCondition object.
     */
    virtual OFCondition close() = 0;

    /**
     * Get traffic statistics
     */
    virtual bool getPeerStatistics(uint64_t* bytesReceived, uint64_t* bytesSent) = 0;

    /**
     * User for calls from external context using pointer->log() syntax.
     * @param level Log level.
     * @param file Source file name.
     * @param line Source file line.
     * @param msg Log message.
     * @see STORAGE_LOG_DEBUG, STORAGE_LOG_ERROR
     */
    void log(enum_somiLogLevel level, const char* file, int line, const char* msg);

protected:
    /// path to the file system folder used as temporary storage
    std::string m_workPath;

    /**
     * Normalize the URL path part. Adds leading '/', removes trailing '/'.
     * @param path Target path where the data must be stored.
     * @return Normalized path part.
     */
    std::string normalizePath(std::string path);
};

#define STORAGE_LOG_DEBUG(msg) log(DELL_debug, __FILE__, __LINE__, msg)
#define STORAGE_LOG_ERROR(msg) log(DELL_error, __FILE__, __LINE__, msg)

/// @brief Abstract File system data storage.
class SomiAbstractFileSystemStorage : public SomiDataStorage
{
public:
    SomiAbstractFileSystemStorage(const SomiLogger& logger, const std::string& workPath);

    /// @copydoc deDataStorage::isOpen
    bool isOpen() override;

    /// @copydoc deDataStorage::write
    OFCondition write(size_t file_offset, const uint8_t* data, size_t size) override;

    /// @copydoc deDataStorage::read
    OFCondition read(size_t file_offset, uint8_t* data, size_t& size) override;

    /// @copydoc deDataStorage::getPeerStatistics
    bool getPeerStatistics(uint64_t* bytes_received, uint64_t* bytes_sent) override;

protected:
    std::fstream m_fstream;
    OFCondition getOpenedFileSize(uint64_t& size);

private:
    void updateStat(size_t g_count, size_t p_count);
    std::shared_mutex m_stat_mutex;
    uint64_t m_bytes_received, m_bytes_sent;
};

/// @brief File system data storage.
class SomiFileSystemStorage : public SomiAbstractFileSystemStorage
{
public:
    ~SomiFileSystemStorage() override;

    static const std::string STORAGE_MARKER_FILE;
    static std::unique_ptr<SomiDataStorage> createInstance(const SomiLogger& logger, const std::string& workPath);

    SomiFileSystemStorage(const SomiFileSystemStorage& other) = delete;
    SomiFileSystemStorage& operator=(const SomiFileSystemStorage& other) = delete;

    /// @copydoc deDataStorage::check
    OFCondition check(const somi::net::Address& url) override;

    /// @copydoc deDataStorage::getStoragePath
    const std::string getStoragePath() const override;

    /// @copydoc deDataStorage::open
    OFCondition open(const std::string& path, const std::string& file_name, Mode mode) override;

    /// @copydoc deDataStorage::size
    OFCondition size(uint64_t& size) override;

    /// @copydoc deDataStorage::exists
    OFCondition exists(const std::string& path, const std::string& file_name) override;

    /// @copydoc deDataStorage::close
    OFCondition close() override;

private:
    std::string m_storage_path, m_full_fs_path;

    using SomiAbstractFileSystemStorage::SomiAbstractFileSystemStorage;

    std::string extractPathPart(const somi::net::Address& url);
    OFCondition isPathOnMountedFileSystem();
    OFCondition openFile(Mode mode);
    bool makeDirectory(std::string dir);
    std::string getFullFSPath(const std::string& local_path, const std::string& file_name);
};

/// @brief AWS S3 data storage.
class SomiS3Storage : public SomiAbstractFileSystemStorage
{
    enum class HttpCode
    {
        OK = 200,
        // PARTIAL_CONTENT = 206,
        NOT_FOUND = 404,
        // FORBIDDEN = 403,
        // INTERNAL_SERVER_ERROR = 500,
        // SERVICE_UNAVAILABLE = 503
    };

    struct SCURL
    {
        CURL* m_curl;
        curl_slist* m_headers;

        SCURL(CURL* curl) : m_curl(curl), m_headers(nullptr)
        {
        }
        ~SCURL()
        {
            if (m_headers)
            {
                curl_slist_free_all(m_headers);
            }
            if (m_curl)
            {
                curl_easy_cleanup(m_curl);
            }
        }
    };

public:
    static const long CONNECT_TIMEOUT_SECONDS;
    static const long TRANSFER_TIMEOUT_SECONDS;

    static std::unique_ptr<SomiDataStorage> createInstance(const SomiLogger& logger,
        const std::string& workPath,
        const std::string& access_key_id,
        const std::string& secret_access_key,
        const std::string& session_token);

    SomiS3Storage() = delete;
    SomiS3Storage(const SomiS3Storage& other) = delete;
    SomiS3Storage& operator=(const SomiS3Storage& other) = delete;

    SomiS3Storage(const SomiLogger& logger,
        const std::string& workPath,
        const std::string& access_key_id,
        const std::string& secret_access_key,
        const std::string& session_token);

    ~SomiS3Storage() override;

    /// @copydoc deDataStorage::check
    OFCondition check(const somi::net::Address& url) override;

    /// @copydoc deDataStorage::getStoragePath
    const std::string getStoragePath() const override;

    /// @copydoc deDataStorage::open
    OFCondition open(const std::string& path, const std::string& file_name, Mode mode) override;

    /// @copydoc deDataStorage::size
    OFCondition size(uint64_t& size) override;

    /// @copydoc deDataStorage::exists
    OFCondition exists(const std::string& path, const std::string& file_name) override;

    /// @copydoc deDataStorage::close
    OFCondition close() override;

    /// @copydoc deDataStorage::getPeerStatistics
    bool getPeerStatistics(uint64_t* bytes_received, uint64_t* bytes_sent) override;

private:
    std::string m_region, m_bucket, m_storage_path, m_full_path, m_tmp_file_name;
    const std::string m_access_key_id, m_secret_access_key, m_session_token;
    bool m_upload_started;
    somi::net::Address m_url;

    OFCondition createOpenedTemporaryFile();

    std::string getFullPath(const std::string& local_path, const std::string& file_name);

    OFCondition getHeadersOnly(const std::string& s3_path, std::unordered_map<std::string, std::string>& headers);
    // parse header_buffer and populate headers
    void parseHttpHeaders(const std::string& header_buffer, std::unordered_map<std::string, std::string>& headers);
    std::string getShortDate(time_t t);
    std::string getISO8601Date(time_t t);
    std::string prepareCanonicalRequestV4(
        const std::string& verb, const std::string& path, const std::map<std::string, std::string>& hdr_map);
    std::string prepareStringForSignV4(const std::string& canonical_request, time_t t);
    std::vector<unsigned char> prepareSigningKeyV4(const std::string& secret_key, time_t t);
    std::string signV4(const std::vector<unsigned char>& signing_key, const std::string& string_to_sign);
    /**
     * Prepare the curl instance for I/O. This function will set the required options for the curl instance.
     * @param s3_path S3 path where the data must be stored.
     *                This is the path part of the URL.
     *                Example: /path/to/file (without the host part).
     *                This path must be normalized (starts with '/').
     * @param verb HTTP verb (GET, PUT, POST, DELETE, etc.).
     * @param curl Output SCURL instance.
     * @param istr Input stream for reading data from. Optional, may be nullptr.
     * @param content_type Content type of the data. Optional, may be empty.
     * @return OFCondition object.
     */
    OFCondition prepareCurlIO(const std::string& s3_path,
        const std::string& verb,
        std::unique_ptr<SCURL>& curl,
        std::istream* istr,
        const std::string& content_type);

    OFCondition writeToS3();
    OFCondition readFromS3();
    OFCondition sizeInS3(uint64_t& size);
    OFCondition lock() const;
    OFCondition unlock() const;
    static std::string getDateForAWS();
    void updateStat(CURL* curl);
    std::shared_mutex m_stat_mutex;
    uint64_t m_bytes_received, m_bytes_sent;
};
#endif