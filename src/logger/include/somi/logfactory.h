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

#ifndef NSSOMI_LOG_STORAGE_FACTORY_H
#define NSSOMI_LOG_STORAGE_FACTORY_H

#include <somi/config.h>

#include <somi/parallel/worker.h>
#include <somi/logger/library.h>

#include <string>
#include <list>
#include <atomic>
#include <thread>
#include <shared_mutex>
#include <unordered_map>
#include <iostream>

#if defined(__GNUC__) && !defined(__clang__)
#include <ext/stdio_filebuf.h>  // __gnu_cxx::stdio_filebuf
#endif

// выключаем для GCC из за ложного срабатывания
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif

#include <regex>

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

#ifdef _MSC_VER
#undef ERROR
#endif

#define SOMI_GLOBAL_LOG "somid"

#define SOMI_RULES_LOG "rules"
#define SOMI_STORAGES_LOG "storages"
#define SOMI_ROUTING_LOG "routes"
#define SOMI_REMOTEAE_LOG "destinations"
#define SOMI_LOCALAE_LOG "local_ae"
#define SOMI_ACL_LOG "acl"
#define SOMI_FILTERS_LOG "filters"
#define SOMI_PROXY_LOG "proxies"
#define SOMI_AEMANAGER_LOG "ae_manager"

#define SOMI_HL7_LOG "hl7_scp"
#define SOMI_HL7SCP_LOG "hl7_scp"
#define SOMI_HL7SCP_MANAGER_LOG "hl7_scp"
#define SOMI_HL7MANAGER_LOG "hl7_scp"
#define SOMI_HL7COMMANDHANDLER_LOG "hl7_handler"
#define SOMI_HL7COMMANDHANDLERMANAGER_LOG "hl7_handler"

#define SOMI_DICOMSCP_LOG "dicom_scp"
#define SOMI_DICOMSCPMANAGER_LOG "dicom_scp"

#define SOMI_DICOMSCU_LOG "dicom_scu"
#define SOMI_DICOMSCUMANAGER_LOG "dicom_scu"

#define SOMI_DICOMCOMMANDHANDLER_LOG "dicom_handler"
#define SOMI_DICOMCOMMANDHANDLERMANAGER_LOG "dicom_handler"

#define SOMI_QUEUE_LOG "queue"
#define SOMI_QUEUEMANAGER_LOG "queue"

#define SOMI_DATAPROCESSOR_LOG "data_processor"

#define SOMI_LICENSEMANAGER_LOG "somid"

#define SOMI_DICOMACCESS_LOG "dicom_access"
#define SOMI_HL7ACCESS_LOG "hl7_access"
#define SOMI_STUDIESSENT_LOG "studies_sent"
#define SOMI_STUDIESRECV_LOG "studies_recv"

#define SOMI_DICOM_MONITOR_MANAGER_LOG "dicom_mon_manager"
#define SOMI_DICOM_MONITOR_LOG "dicom_monitor"

#define SOMI_DICOMPRIORS_LOG "priors"

#define SOMI_DICOMVNA_LOG "vna"

#define SOMI_DCMINOUT_LOG "dcmnet"
#define SOMI_HL7INOUT_LOG "hl7net"
#define SOMI_LUACACHE_LOG "lua_cache"

#define SOMI_WEBAPI_LOG "webapi"
#define SOMI_AUDIT_LOG "audit"
#define SOMI_AUTOMAN_LOG "automan"

/// @brief Turn off embedded log rotation
#define SOMI_LOGROTATE_SIZE_OFF 0

/// @brief Turn off embedded log rotation
#define SOMI_LOGROTATE_COUNT_OFF 0

/// @brief Embedded logs rotation by default.
///        The max log file size is 10Mb for somid.
///        Configure it using logfactory.yml
#define SOMI_DEFAULT_LOGROTATE_MAXSIZE 10485760

/// @brief Max log rotate count is 2 for somid.
///        Configure it using logfactory.yml
#define SOMI_DEFAULT_LOGROTATE_COUNT 2

/// @brief Embedded logs compression is turned off by default.
///        Configure it using logfactory.yml
#define SOMI_LOGCOMPRESS_OFF -1

/// @brief Cleanup is off by default.
///        Configure it using logfactory.yml
#define SOMI_CLEANUP_OFF -1

/// @brief Default cleanup priority.
///        Configure it using logfactory.yml
#define SOMI_DEFAULT_PRIORITY 0

/// @brief Default log flush interval in seconds.
#define SOMI_DEFAULT_LOGFLUSH_INTERVAL 3

/// @brief Max log flush interval in seconds.
#define SOMI_LOGFLUSH_INTERVAL_MAX 30

namespace somi::log::detail
{
inline const char* toPrintfArg(const std::string& s) noexcept
{
    return s.c_str();
}

inline const char* toPrintfArg(const char* s) noexcept
{
    return s;
}

template<typename T>
    requires(!std::same_as<std::remove_cvref_t<T>, std::string>)
decltype(auto) toPrintfArg(T&& val) noexcept
{
    return std::forward<T>(val);
}

template<typename... Args>
auto makePrintfTuple(Args&&... args) noexcept
{
    return std::make_tuple(toPrintfArg(std::forward<Args>(args))...);
}
}

enum enum_somiLogLevel
{
    /** do not change log level (for filters inheritance)
     */
    DELL_default = -1,
    /** no log messages (only used as a filter)
     */
    DELL_none = 0,
    /** audit only messages
     */
    DELL_audit = 1,
    /** only error messages
     */
    DELL_error = 3,
    /** warning messages (includes DELL_error)
     */
    DELL_warning = 4,
    /** notice messages (includes DELL_warning)
     */
    DELL_notice = 5,
    /** informational messages (includes DELL_notice)
     */
    DELL_informational = 6,
    /** debug messages (includes DELL_informational)
     */
    DELL_debug = 7
};

enum_somiLogLevel str_to_somiLogLevel(const char* str);
const char* somiLogLevel_to_str(enum_somiLogLevel value);

typedef std::map<std::string, std::string> tLogMetainfo;

/**
 * @brief Module log rotation configuration.
 */
struct SomiLogModuleConfig
{
    /**
     * @brief Maximum allowed log file size.
     *        Log file is rotated only if they grow bigger then size bytes.
     */
    size_t _size;

    /**
     * @brief Log files are rotated count times before being removed.
     *        If count is 0, old versions are removed rather than rotated.
     */
    unsigned int _rotate_count;

    /**
     * @brief _compress == -1  means no compression (default),
     *        _compress > 0 && _compress <= 100 means "compress=NN", for example 50 means "compress=50",
     *        _compress == 0 means compress=all - compress all rotated files.
     */
    int _compress;

    /**
     *  @brief _cleanup ==-1  means no cleanup (default),
     *         _cleanup >= 0 remove the olds .gz file when the allocated partition space is more than _cleanup %
     */
    int _cleanup;

    /**
     *  @brief _priority should be in range [0..100], default value is 0 (minimum priority),
     */
    unsigned int _priority;

    /**
     * @brief Flush interval in seconds.
     *        If 0, bufferization is turned off.
     *        If > 0, flush is performed after each _flush seconds.
     */
    unsigned int _flush;

    /**
     * @brief Exclude this log from any processing.
     */
    bool _exclude;

    SomiLogModuleConfig(size_t size, unsigned int rotate_count)
    : _size(size)
    , _rotate_count(rotate_count)
    , _compress(SOMI_LOGCOMPRESS_OFF)
    , _cleanup(SOMI_CLEANUP_OFF)
    , _priority(SOMI_DEFAULT_PRIORITY)
    , _flush(SOMI_DEFAULT_LOGFLUSH_INTERVAL)
    , _exclude(false)
    {
    }

    SomiLogModuleConfig() : SomiLogModuleConfig(SOMI_LOGROTATE_SIZE_OFF, SOMI_LOGROTATE_COUNT_OFF)
    {
    }
};

class somiLogCompressor;

class SomiLogStorageInterface
{
public:
    virtual bool writeMessage(enum_somiLogLevel level,
        enum_somiLogLevel userFilter,
        const char* fileName,
        int lineNo,
        const tLogMetainfo& metainfo,
        std::string_view message);

    __attribute__((format(printf, 7, 0))) virtual bool writeVAMessage(enum_somiLogLevel level,
        enum_somiLogLevel userFilter,
        const char* fileName,
        int lineNo,
        const tLogMetainfo& metainfo,
        const char* format,
        va_list argptr);

    __attribute__((format(printf, 7, 8))) bool writeVMessage(enum_somiLogLevel level,
        enum_somiLogLevel userFilter,
        const char* fileName,
        int lineNo,
        const tLogMetainfo& metainfo,
        const char* format,
        ...);

    virtual enum_somiLogLevel getFilter() const;

    virtual bool checkFilter(enum_somiLogLevel level, enum_somiLogLevel userFilter = DELL_default) const;

    virtual ~SomiLogStorageInterface() = default;
};

class SomiLogStorage : public SomiLogStorageInterface
{
public:
    /** constructor
     * @param module       - log storage name
     * @param filename     - log storage destination file (.log)
     */
    SomiLogStorage(std::string_view module, std::string filename);

    ~SomiLogStorage() override;

    bool writeMessage(enum_somiLogLevel level,
        enum_somiLogLevel userFilter,
        const char* fileName,
        int lineNo,
        const tLogMetainfo& metainfo,
        std::string_view message) override;

    __attribute__((format(printf, 7, 0))) bool writeVAMessage(enum_somiLogLevel level,
        enum_somiLogLevel userFilter,
        const char* fileName,
        int lineNo,
        const tLogMetainfo& metainfo,
        const char* format,
        va_list argptr) override;

    const std::string& getModuleName() const
    {
        return m_module;
    }

    /**
     * Set a module-related configuration data.
     * @param cfg configuration.
     * @see somiLogModuleConfig
     */
    void setConfig(const SomiLogModuleConfig& cfg)
    {
        m_cfg = cfg;
    }

    /**
     * Get a const reference to a module configuration.
     * @return const reference to a module configuration.
     * @see somiLogModuleConfig
     */
    const SomiLogModuleConfig& getConfig() const
    {
        return m_cfg;
    }

    bool setFilter(enum_somiLogLevel filter);

    enum_somiLogLevel getFilter() const override;

    void setSyslogFilter(enum_somiLogLevel filter);
    void setWritePlainLogs(bool value)
    {
        m_plaintext = value;
    }
    bool getWritePlainLogs() const
    {
        return m_plaintext;
    }

    void setWriteSystemdLogs(bool value)
    {
        m_journald = value;
    }

    bool getWriteSystemdLogs() const
    {
        return m_journald;
    }

    /** checks whether the current filter allows out of messages of the given status level.
     *  @param level status level to be checked
     *  @return true if message should be written, false otherwise
     */
    bool checkFilter(enum_somiLogLevel level, enum_somiLogLevel userFilter) const override
    {
        enum_somiLogLevel _Filter = userFilter == DELL_default ? Filter : userFilter;

        return !UseFilter || ((level != DELL_none) && (level <= _Filter));
    }

    void cfgUseFilter(bool value)
    {
        UseFilter = value;
    }

    void cfgUseIndentation(bool value)
    {
        m_useIndentation = value;
    }

    void cfgWriteTimestamp(bool value)
    {
        m_writeTimestamp = value;
    }

    void cfgWriteLevel(bool value)
    {
        m_writeLevel = value;
    }

    void cfgWriteModule(bool value)
    {
        m_writeModule = value;
    }

    const std::string& logFilename() const
    {
        return m_filename;
    }

    /**
     * @brief Check log file size and rotate it if size is exceed.
     * @see somiLogModuleConfig::_size
     * @see somiLogModuleConfig::_rotate_count
     */
    void rotateLogFile();

    /**
     * @brief Compress the oldest rotated file if the log partition
     *        allocated space is more than configured.
     * @see somiLogModuleConfig::_compress
     */
    bool compressLogFile();

    /**
     * @brief Cancel compression and remove incompleted .gz file.
     *
     */
    void cancelCompression();

    /**
     * @brief Remove the oldest rotated file if allocated partition space exceeds the
     *        threshold for this specific module.
     * @return True if some file was removed. Otherwise it returns false.
     * @see somiLogModuleConfig::_cleanup
     */
    bool cleanupLogFile();

    /**
     * @brief Flush the log file.
     * @param t Current time.
     * @return Number of seconds remain to the next flush or -1 when buffering is disabled.
     */
    int flush(uint64_t t);

protected:
    /// @brief module name
    std::string m_module;

    /// @brief a full path to the log file
    std::string m_filename;

    void writeMessage(std::string& str,
        const tLogMetainfo& metainfo,
        std::string_view message,
        unsigned int indent = 3,
        const char* fileName = NULL,
        int lineNo = 0) const;

    bool writeFile(enum_somiLogLevel level, enum_somiLogLevel userFilter, bool filterMessage, std::string_view message);

private:
    /** log file stream */
    class FILEWrapper
    {
    public:
        FILEWrapper(FILE* f, const std::string& fname);
        ~FILEWrapper();
        operator FILE*() const;
        operator bool() const;

    private:
        FILEWrapper(const FILEWrapper&) = delete;
        FILEWrapper(FILEWrapper&&) = delete;
        FILEWrapper& operator=(const FILEWrapper&) = delete;
        FILEWrapper& operator=(FILEWrapper&&) = delete;

        FILE* m_file;
        std::string m_file_name;
    };
    std::unique_ptr<FILEWrapper> File;

    // set to true if want to write messages to plain text logs
    bool m_plaintext;

    bool m_journald;

    /** log message filter */
    enum_somiLogLevel Filter;

    /** SYSlog message filter */
    enum_somiLogLevel syslogFilter;

    /** mutex protecting access to member variables */
    std::shared_mutex m_theLocker;

    /** filter messages by level, enabled by default */
    bool UseFilter;

    /** format message: add time, level, module name, padd. enabled by default */
    bool m_useIndentation;
    bool m_writeTimestamp;
    bool m_writeLevel;
    bool m_writeModule;

    /// @brief Possible compression states
    enum class CompressionState
    {

        /// @brief Check if compression is required.
        CHECK,

        /// @brief Nothing to do, the caller can repeat the call compressLogFile() later.
        NOTHING_TO_DO,

        /// @brief Compressed file name must be obtained.
        GET_FILE_NAME_FOR_COMPRESSION,

        /// @brief Perform compression step (compress one block).
        COMPRESSION,

        /// @brief The status after successfull COMPRESSION step, caller should check if it can continue and call
        /// compressLogFile() again.
        YIELD
    };

    SomiLogModuleConfig m_cfg;
    /**
     * @brief This variable contains the current compression state.
     * @see CompressionState
     */
    CompressionState m_compressionState;
    uint64_t m_lastFlushTime;
    std::unique_ptr<somiLogCompressor> m_compressor;

    /**
     * @brief Find the oldest .log rotated file for the following compression,
     *        pass the found name to m_compressor.
     *        This method changes m_compressionState.
     * @see m_compressionState
     */
    void getFileNameForCompression();

    /**
     * @brief Find the oldest module-X-YYYYMMDD.ext file with defined extention.
     * @param ext Extension. It must look like "log" or "log\\.gz".
     * @param file_name Found file name.
     */
    bool getOldestRotatedFileNameWithExtension(const std::string& ext, std::string& file_name);

    /**
     * @brief Compress one block.
     *
     */
    void doCompression();

    /**
     * @brief Check if compression is required,
     *        set m_compressionState to the appropriate value.
     */
    void isCompressionRequired();

    /**
     * @brief Check if the allocated partition space is more then provided threshold in percent.
     * @brief Get the allocated partition space in percent.
     * @param result Result in percent.
     * @return false if error
     */
    bool getAllocatedSpacePercent(double& result) const;

    /**
     * @brief Get the allocated partition space in bytes.
     * @param total_bytes Total space in bytes.
     * @param bytes_free Free space in bytes.
     * @return false if error
     */
    bool getAllocatedSpace(uint64_t& total_bytes, uint64_t& bytes_free) const;

    /**
     * @brief Escape string to avoid special characters in regular expressions.
     * @param str Input string.
     * @return Escaped string.
     */
    std::string escapeForRegex(const std::string& str);

    /**
     * @brief Prepare regular expression for log file selection.
     * @param ext Extension. It must look like "log" or "log\\.gz".
     * @return Regular expression object.
     */
    std::regex prepareLogSelectionRegex(const std::string& ext);

    /**
     * @brief Keeps the rotated file full path and its number.
     */
    struct somiRotatedFileInfo
    {
        std::string _file_name;
        unsigned long long _number;

        somiRotatedFileInfo(const std::string& file_name, unsigned long long number) : _file_name(file_name), _number(number)
        {
        }
    };
    /**
     * @brief Load only rotated files (.log + .log.gz) sorted by their number according to ascending param.
     * @param ascending If true, files are sorted by their numbers in ascending order. Otherwise they are sorted in descending
     * order.
     * @param rotated_files Output: List of sorted rotated somiRotatedFileInfo<file_name, number>.
     */
    void loadSortedRotatedFiles(bool ascending, std::vector<somiRotatedFileInfo>& rotated_files);
};

class SomiLogStorageFactory;

class SomiLogger
{
public:
    SomiLogger() : m_log(0), m_logFilter(DELL_default)
    {
    }
    SomiLogger(SomiLogStorageFactory* factory, std::string module);
    SomiLogger(SomiLogStorageInterface* lsi);
    SomiLogger(const SomiLogger& that) = default;

    virtual ~SomiLogger()
    {
    }

    virtual void setLogStorage(SomiLogStorageInterface* log)
    {
        m_log = log;
    }

    inline SomiLogStorageInterface* getLogStorage() const
    {
        return m_log;
    }

    void chainLog(SomiLogger* object) const;
    void chainLog(SomiLogger& object) const
    {
        return chainLog(&object);
    }

    inline bool checkLevelVerbosity(enum_somiLogLevel level) const
    {
        return m_log ? m_log->checkFilter(level, m_logFilter) : false;
    }

    inline bool debugLevelVerbosity() const
    {
        return checkLevelVerbosity(DELL_debug);
    }

    inline bool infoLevelVerbosity() const
    {
        return checkLevelVerbosity(DELL_informational);
    }

    inline bool warningLevelVerbosity() const
    {
        return checkLevelVerbosity(DELL_warning);
    }

    inline bool errorLevelVerbosity() const
    {
        return checkLevelVerbosity(DELL_error);
    }

    inline bool auditLevelVerbosity() const
    {
        return checkLevelVerbosity(DELL_audit);
    }

    void extLOG(enum_somiLogLevel level, const char* fileName, int lineNo, std::string_view msg);

    __attribute__((format(printf, 5, 6))) void extVLOG(
        enum_somiLogLevel level, const char* fileName, int lineNo, const char* fmt, ...);

    virtual void setLogFilter(enum_somiLogLevel filter)
    {
        if (filter > m_logFilter)
            m_logFilter = filter;
    }

    enum_somiLogLevel getLogFilter() const
    {
        // если политика логгера не определена
        // следуем настройкам прикреплённого хранилища
        if (m_logFilter == DELL_default)
        {
            if (m_log)
                return m_log->getFilter();
        }
        return m_logFilter;
    }

    const tLogMetainfo& getLogMetainfo() const
    {
        return m_logMetainfo;
    }

    std::string getLogPrefix() const;
    void setLogPrefix(const std::string prefix);

    void setLogMetainfo(const tLogMetainfo& prefix);
    void addLogMetainfo(const std::string name, const std::string value);

    uint64_t getLogChainId() const;

    void setLogChainId(uint64_t id);

    const tLogMetainfo unitedMetaInfo(const tLogMetainfo& metainfo) const;

protected:
    SomiLogStorageInterface* m_log;

    // we can use this flag to override somiLogFile settings
    enum_somiLogLevel m_logFilter;

private:
    tLogMetainfo m_logMetainfo;
};

class SomiLogStorageFactory : public somi::parallel::worker
{
public:
    SomiLogStorageFactory(std::string path, size_t max_log_size, unsigned int rotate_count);
    ~SomiLogStorageFactory(void) override;

    /** initializes internal structures, reads configuration, starts periodic checks
     * @param conf_file_name - input, string, path to a configuration file
     * @return boolean [true]: ok, [false]: failed to read config etc
     */
    bool open(std::string conf_file_name);

    /* returns somiLog class
     *
     */
    virtual SomiLogStorage* getLogStorage(std::string_view module, bool create = true);
    void closeLogStorage(std::string_view module);

    bool writeMessage(const char* module, enum_somiLogLevel level, std::string_view message);
    bool setFilter(enum_somiLogLevel filter);
    enum_somiLogLevel getFilter() const;

    void setSyslogFilter(enum_somiLogLevel filter);
    enum_somiLogLevel getSyslogFilter() const;

    void setWritePlainLogs(bool value);
    bool getWritePlainLogs() const
    {
        return m_plain_text;
    }

    void setWriteSystemdLogs(bool value);
    bool getWriteSystemdLogs() const
    {
        return m_journald;
    }

    // if set forces output from different modules to the single
    void redirectModule(std::string name);

protected:
    // list of configs by a module name
    // '*' record contains a general config
    std::unordered_map<std::string, SomiLogModuleConfig> m_modules_config;

    // read loggging factory settings from LIB/logrotate.yml
    bool readConfig(std::string file_name);

private:
    enum_somiLogLevel m_filter;
    enum_somiLogLevel m_syslog_filter;
    bool m_plain_text;
    bool m_journald;
    std::list<std::unique_ptr<SomiLogStorage>> m_storages;
    std::string m_path;
    std::string m_redirect_module;

    std::shared_mutex m_theLocker;

    /// @brief The last compressed module name.
    std::string m_lastCompressedModule;

    /// @brief Default logging configuration for modules.
    const SomiLogModuleConfig m_default_module_config;

    /// Rotate logs.
    void rotateLogs();

    /**
     * Compress logs.
     * Call this method without extra pauses while it returns true.
     * If it returns false, take a pause.
     * @return true if there are one or more log files to compress. Otherwise it returns false.
     */
    bool compressLogs();

    /**
     * @brief Cancel compression, remove unfinished .gz files.
     *        This method should be called when rotationRoutine is about to complete.
     * @see rotationRoutine.
     */
    void cancelCompression();

    /**
     * @brief Cleanup oldeds logs when allocated partition space exceeds the specific thersholds.
     */
    void cleanupLogs();

    /**
     * @brief Flush all logs.
     * @return Number of seconds remain to the next flush or SOMI_LOGFLUSH_INTERVAL_MAX
     * when buffering is completely disabled for all the loggers.
     */
    int flushLogs();

    /**
     * @brief Get configuration for particular module.
     * @param module_name Modile name
     * @return Module configuration.
     * @see somiLogModuleConfig
     */
    SomiLogModuleConfig getConfig(const std::string& module_name);

    /**
     * @brief Get sorted storages according to their cleanup/rotate priority.
     * @param sorted_storages Output: Sorted storages.
     * @attention Use somiWrRdLocker locker(&m_theLocker); before calling this method.
     */
    void getSortedStoragesByPriority(std::vector<SomiLogStorage*>& sorted_storages) const;

    void run() override;
};

extern tLogMetainfo cLogEmptyMetainfo;

#define global__LOG(level, fileName, lineNo, msg)                                                            \
    if (somi::log::getLogger())                                                                              \
    {                                                                                                        \
        somi::log::getLogger()->writeMessage(level, DELL_default, fileName, lineNo, cLogEmptyMetainfo, msg); \
    }                                                                                                        \
    else                                                                                                     \
    {                                                                                                        \
        std::cerr << msg << std::endl;                                                                       \
    }
#define global__VLOG(level, fileName, lineNo, fmt, ...)                                               \
    if (somi::log::getLogger())                                                                       \
    {                                                                                                 \
        std::apply(                                                                                   \
            [&](auto&&... unpacked_args)                                                              \
            {                                                                                         \
                somi::log::getLogger()->writeVMessage(                                                \
                    level, DELL_default, fileName, lineNo, cLogEmptyMetainfo, fmt, unpacked_args...); \
            },                                                                                        \
            somi::log::detail::makePrintfTuple(__VA_ARGS__));                                         \
    }                                                                                                 \
    else                                                                                              \
    {                                                                                                 \
        std::apply(                                                                                   \
            [&](auto&&... unpacked_args)                                                              \
            {                                                                                         \
                fprintf(stderr, fmt, unpacked_args...);                                               \
                fputs("\n", stderr);                                                                  \
            },                                                                                        \
            somi::log::detail::makePrintfTuple(__VA_ARGS__));                                         \
    }

#define class__LOG(level, fileName, lineNo, msg)                                              \
    if (m_log)                                                                                \
    {                                                                                         \
        if (checkLevelVerbosity(level))                                                       \
        {                                                                                     \
            m_log->writeMessage(level, m_logFilter, fileName, lineNo, getLogMetainfo(), msg); \
        }                                                                                     \
    }                                                                                         \
    else                                                                                      \
    {                                                                                         \
        std::cerr << msg << std::endl;                                                        \
    }
#define class__VLOG(level, fileName, lineNo, fmt, ...)                                                                   \
    if (m_log)                                                                                                           \
    {                                                                                                                    \
        if (checkLevelVerbosity(level))                                                                                  \
        {                                                                                                                \
            std::apply(                                                                                                  \
                [&](auto&&... unpacked_args)                                                                             \
                {                                                                                                        \
                    m_log->writeVMessage(level, m_logFilter, fileName, lineNo, getLogMetainfo(), fmt, unpacked_args...); \
                },                                                                                                       \
                somi::log::detail::makePrintfTuple(__VA_ARGS__));                                                        \
        }                                                                                                                \
    }                                                                                                                    \
    else                                                                                                                 \
    {                                                                                                                    \
        std::apply(                                                                                                      \
            [&](auto&&... unpacked_args)                                                                                 \
            {                                                                                                            \
                fprintf(stderr, fmt, unpacked_args...);                                                                  \
                fputs("\n", stderr);                                                                                     \
            },                                                                                                           \
            somi::log::detail::makePrintfTuple(__VA_ARGS__));                                                            \
    }

#define LOCAL_LOG(name) __local_log_##name
#define DEFINE_LOCAL_LOG(name) SomiLogger LOCAL_LOG(name)
#define DEFINE_LOCAL_LOG2(name, ptr) SomiLogger LOCAL_LOG(name)(ptr != nullptr ? *ptr : *this)

#define class__LLOG(name, level, fileName, lineNo, msg)                                                              \
    {                                                                                                                \
        auto class__LLOG_log = LOCAL_LOG(name).getLogStorage();                                                      \
        if (class__LLOG_log)                                                                                         \
        {                                                                                                            \
            if (LOCAL_LOG(name).checkLevelVerbosity(level))                                                          \
            {                                                                                                        \
                class__LLOG_log->writeMessage(                                                                       \
                    level, LOCAL_LOG(name).getLogFilter(), fileName, lineNo, LOCAL_LOG(name).getLogMetainfo(), msg); \
            }                                                                                                        \
        }                                                                                                            \
        else                                                                                                         \
        {                                                                                                            \
            std::cerr << msg << std::endl;                                                                           \
        }                                                                                                            \
    }

#define class__VLLOG(name, level, fileName, lineNo, fmt, ...)         \
    {                                                                 \
        auto class__LLOG_log = LOCAL_LOG(name).getLogStorage();       \
        if (class__LLOG_log)                                          \
        {                                                             \
            if (LOCAL_LOG(name).checkLevelVerbosity(level))           \
            {                                                         \
                std::apply(                                           \
                    [&](auto&&... unpacked_args)                      \
                    {                                                 \
                        class__LLOG_log->writeVMessage(level,         \
                            LOCAL_LOG(name).getLogFilter(),           \
                            fileName,                                 \
                            lineNo,                                   \
                            LOCAL_LOG(name).getLogMetainfo(),         \
                            fmt,                                      \
                            unpacked_args...);                        \
                    },                                                \
                    somi::log::detail::makePrintfTuple(__VA_ARGS__)); \
            }                                                         \
        }                                                             \
        else                                                          \
        {                                                             \
            std::apply(                                               \
                [&](auto&&... unpacked_args)                          \
                {                                                     \
                    fprintf(stderr, fmt, unpacked_args...);           \
                    fputs("\n", stderr);                              \
                },                                                    \
                somi::log::detail::makePrintfTuple(__VA_ARGS__));     \
        }                                                             \
    }

#define somiLOG_AUDIT(msg)                                                                               \
    {                                                                                                    \
        SomiLogger _audit_logger(somi::log::getFactory(), SOMI_AUDIT_LOG);                               \
        auto _audit_logger_s = _audit_logger.getLogStorage();                                            \
        if (_audit_logger_s)                                                                             \
        {                                                                                                \
            _audit_logger_s->writeMessage(DELL_audit, DELL_default, nullptr, 0, cLogEmptyMetainfo, msg); \
        }                                                                                                \
        else                                                                                             \
            global__LOG(DELL_audit, NULL, 0, msg);                                                       \
    }

#define somiVLOG_AUDIT(fmt, ...)                                                                         \
    {                                                                                                    \
        SomiLogger _audit_logger(somi::log::getFactory(), SOMI_AUDIT_LOG);                               \
        auto _audit_logger_s = _audit_logger.getLogStorage();                                            \
        if (_audit_logger_s)                                                                             \
        {                                                                                                \
            std::apply(                                                                                  \
                [&](auto&&... unpacked_args)                                                             \
                {                                                                                        \
                    _audit_logger_s->writeVMessage(                                                      \
                        DELL_audit, DELL_default, nullptr, 0, cLogEmptyMetainfo, fmt, unpacked_args...); \
                },                                                                                       \
                somi::log::detail::makePrintfTuple(__VA_ARGS__));                                        \
        }                                                                                                \
        else                                                                                             \
        {                                                                                                \
            global__VLOG(DELL_audit, NULL, 0, fmt, __VA_ARGS__);                                         \
        }                                                                                                \
    }

#define somiLOG_ERR(msg) global__LOG(DELL_error, __FILE__, __LINE__, msg)
#define somiVLOG_ERR(fmt, ...) global__VLOG(DELL_error, __FILE__, __LINE__, fmt, __VA_ARGS__)

#define somiLOG_WARN(msg) global__LOG(DELL_warning, NULL, 0, msg)
#define somiVLOG_WARN(fmt, ...) global__VLOG(DELL_warning, NULL, 0, fmt, __VA_ARGS__)

#define somiLOG_NOTICE(msg) global__LOG(DELL_notice, NULL, 0, msg)
#define somiVLOG_NOTICE(fmt, ...) global__VLOG(DELL_notice, NULL, 0, fmt, __VA_ARGS__)

#define somiLOG_INFO(msg) global__LOG(DELL_informational, NULL, 0, msg)
#define somiVLOG_INFO(fmt, ...) global__VLOG(DELL_informational, NULL, 0, fmt, __VA_ARGS__)

#define somiLOG_DEBUG(msg) global__LOG(DELL_debug, __FILE__, __LINE__, msg)
#define somiVLOG_DEBUG(fmt, ...) global__VLOG(DELL_debug, __FILE__, __LINE__, fmt, __VA_ARGS__)

#define _somiLOG_AUDIT(msg) class__LOG(DELL_audit, NULL, 0, msg)
#define _somiVLOG_AUDIT(fmt, ...) class__VLOG(DELL_audit, NULL, 0, fmt, __VA_ARGS__)

#define _somiLOG_ERR(msg) class__LOG(DELL_error, __FILE__, __LINE__, msg)
#define _somiVLOG_ERR(fmt, ...) class__VLOG(DELL_error, __FILE__, __LINE__, fmt, __VA_ARGS__)

#define _somiLLOG_ERR(name, msg) class__LLOG(name, DELL_error, __FILE__, __LINE__, msg)
#define _somiVLLOG_ERR(name, fmt, ...) class__VLLOG(name, DELL_error, __FILE__, __LINE__, fmt, __VA_ARGS__)

#define _somiLOG_WARN(msg) class__LOG(DELL_warning, NULL, 0, msg)
#define _somiVLOG_WARN(fmt, ...) class__VLOG(DELL_warning, NULL, 0, fmt, __VA_ARGS__)

#define _somiLLOG_WARN(name, msg) class__LLOG(name, DELL_warning, NULL, 0, msg)
#define _somiVLLOG_WARN(name, fmt, ...) class__VLLOG(name, DELL_warning, NULL, 0, fmt, __VA_ARGS__)

#define _somiLOG_NOTICE(msg) class__LOG(DELL_notice, NULL, 0, msg)
#define _somiVLOG_NOTICE(fmt, ...) class__VLOG(DELL_notice, NULL, 0, fmt, __VA_ARGS__)

#define _somiLLOG_NOTICE(name, msg) class__LLOG(DELL_notice, NULL, 0, msg)
#define _somiVLLOG_NOTICE(name, fmt, ...) class__VLLOG(DELL_notice, NULL, 0, fmt, __VA_ARGS__)

#define _somiLOG_INFO(msg) class__LOG(DELL_informational, NULL, 0, msg)
#define _somiVLOG_INFO(fmt, ...) class__VLOG(DELL_informational, NULL, 0, fmt, __VA_ARGS__)

#define _somiLLOG_INFO(name, msg) class__LLOG(name, DELL_informational, NULL, 0, msg)
#define _somiVLLOG_INFO(name, fmt, ...) class__VLLOG(name, DELL_informational, NULL, 0, fmt, __VA_ARGS__)

#define _somiLOG_DEBUG(msg) class__LOG(DELL_debug, __FILE__, __LINE__, msg)
#define _somiVLOG_DEBUG(fmt, ...) class__VLOG(DELL_debug, __FILE__, __LINE__, fmt, __VA_ARGS__)

#define _somiLLOG_DEBUG(name, msg) class__LLOG(name, DELL_debug, __FILE__, __LINE__, msg)
#define _somiVLLOG_DEBUG(name, fmt, ...) class__VLLOG(name, DELL_debug, __FILE__, __LINE__, fmt, __VA_ARGS__)

#define _somiLOG_STREAM() m_log ? m_log->getFile() : STD_NAMESPACE cerr

#endif