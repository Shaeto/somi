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
#include <somi/logfactory.h>
#include <somi/utils/utils.h>
#include <somi/utils/fsutils.h>
#include <somi/utils/strutil.h>
#include <somi/utils/fmt.h>
#include <dcmtk/ofstd/ofconsol.h>
#include <zlib.h>
#include <sys/types.h>
#include <dcmtk/config/osconfig.h>
#include <errno.h>
#include <inttypes.h>
#include <sys/uio.h>
#include <time.h>
#if defined(ENABLE_LOGFACTORY_CONFIG)
#include <yaml-cpp/yaml.h>
#endif
#include <somi/logger/library.h>
#include <somi/parallel/worker.h>
#include <cstring>
#include <limits>
#include <cctype>
#include <chrono>
#include <compare>
#include <cstdio>
#include <exception>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <ostream>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif
#ifdef HAVE_IO_H
#include <io.h> /* for access() on Win32 */
#endif
#include <fcntl.h>

#ifdef HAVE_SYSLOG
#include <syslog.h>
#endif

#if defined(HAVE_LIBSYSTEMD)
#include <systemd/sd-journal.h>
#endif

#include <stdarg.h>
#include <algorithm>
#include <filesystem>

#ifdef _MSC_VER
#undef ERROR
#endif

enum_somiLogLevel str_to_somiLogLevel(const char* str)
{
    if (!STRCOMPARE_NOCASE(str, "none"))
    {
        return DELL_none;
    }
    else if (!STRCOMPARE_NOCASE(str, "error"))
    {
        return DELL_error;
    }
    else if (!STRCOMPARE_NOCASE(str, "warning"))
    {
        return DELL_warning;
    }
    else if (!STRCOMPARE_NOCASE(str, "notification"))
    {
        return DELL_notice;
    }
    else if (!STRCOMPARE_NOCASE(str, "informational"))
    {
        return DELL_informational;
    }
    else if (!STRCOMPARE_NOCASE(str, "debug"))
    {
        return DELL_debug;
    }
    else if (!STRCOMPARE_NOCASE(str, "default"))
    {
        return DELL_default;
    }
    return DELL_none;
}

const char* somiLogLevel_to_str(enum_somiLogLevel value)
{
    switch (value)
    {
        case DELL_none:
            return "none";
        case DELL_audit:
            return "audit";
        case DELL_error:
            return "error";
        case DELL_warning:
            return "warning";
        case DELL_notice:
            return "notification";
        case DELL_informational:
            return "informational";
        case DELL_debug:
            return "debug";
        case DELL_default:
            return "default";
    }
    return "none";
}

#ifdef ENABLE_LOGFACTORY_CONFIG
__attribute__((format(printf, 3, 4))) static void fnLogConsole(
    [[maybe_unused]] const char* file, [[maybe_unused]] int line, const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);

    std::string timestamp;

    {
        uint64_t good_now = getTimeMilliseconds();
        time_t now = static_cast<time_t>(good_now / 1000);
        unsigned int short_now = static_cast<unsigned int>(good_now % 1000);

        timestamp.resize(128);

#ifdef _MSC_VER
        struct tm t;
        localtime_s(&t, &now);
        int printed = snprintf(timestamp.data(),
            timestamp.length() - 1,
            "%04d-%02d-%02d %02d:%02d:%02d.%u",
            t.tm_year + 1900,
            t.tm_mon + 1,
            t.tm_mday,
            t.tm_hour,
            t.tm_min,
            t.tm_sec,
            short_now);
#else
        struct tm t;
        localtime_r(&now, &t);
        int printed = snprintf(timestamp.data(),
            timestamp.length() - 1,
            "%04d-%02d-%02d %02d:%02d:%02d.%u",
            t.tm_year + 1900,
            t.tm_mon + 1,
            t.tm_mday,
            t.tm_hour,
            t.tm_min,
            t.tm_sec,
            short_now);
#endif
        if (printed < 0)
        {
            timestamp = "1970-01-01 00:00:00";
        }
        else
            timestamp.resize(static_cast<size_t>(printed));
    }

    char buf[65535];
    int num_printf_chars = std::vsnprintf(buf, sizeof(buf), fmt, args);

    if (num_printf_chars > 0)
    {
        auto& ostr = ofConsole.lockCout();
        ostr << timestamp << ", Level: INFO, "
             << std::string_view(buf, std::min(static_cast<size_t>(num_printf_chars), sizeof(buf) - 1)) << std::endl;
        ofConsole.unlockCout();
    }

    va_end(args);
}

#define logConsole(...)                                \
    if (somi::log::isConsoleEnabled())                 \
    {                                                  \
        fnLogConsole(__FILE__, __LINE__, __VA_ARGS__); \
    }
#else
#define logConsole(...)
#endif

tLogMetainfo cLogEmptyMetainfo = {};

/**
 * @brief GZ Gompressor for log files.
 *        Performs block by block compression using ZLib.
 * @see https://www.zlib.net/manual.html
 */
class somiLogCompressor
{
public:
    /**
     * @brief Possible result codes
     */
    enum class Result
    {
        /// @brief Compression is in progress.
        IN_PROGRESS,

        /// @brief Compression is completed successfully.
        COMPLETED,

        /// @brief Some error has occured.
        ERROR,

        /// @brief Input file name is not set.
        FILENAME_NOT_SET
    };

    somiLogCompressor();

    virtual ~somiLogCompressor();

    /**
     * @brief the source file name for compression.
     *        The output file will have the same name plus .gz extension.
     * @param input_file Input file name.
     */
    void setSrcFileName(const std::string& input_file);

    /**
     * @brief Get the source file name.
     * @return file name.
     * @see setSrcFileName
     */
    const std::string& getSrcFileName() const
    {
        return m_input_file;
    }

    /**
     * @brief Get the destination (gzipped) file name.
     * @return file name.
     */
    const std::string& getDstFileName() const
    {
        return m_output_file;
    }

    /**
     * @brief Compress one block.
     * @return compression result.
     * @see Result
     */
    Result doCompression();

    /**
     * @brief Cancel compression, remove unfinished .gz file if it exists.
     */
    void cancel();

private:
    /**
     * Possible compressor states.
     * The idea is based on Finite State Machine (FSM).
     * @see https://en.wikipedia.org/wiki/Finite-state_machine
     */
    enum class State
    {
        /// Initial state.
        FILENAME_NOT_SET,

        /// Input file name is set, compressor can starts its main work.
        START,

        /// Something went wrong. Compressor cleanups its state.
        ERROR,

        /// Compress one block
        COMPRESS_BLOCK,

        /// Pass control to the caller, compression is not completed yet.
        YIELD,

        /// Close all files, then remove input file. Compression is done.
        CLOSE_FILES,

        /// Remove input file.
        REMOVE_INPUT_FILE,

        /// Compression succesfully completed. Compressor cleanups its state.
        COMPLETED
    };

    /// @brief Input file name
    std::string m_input_file;

    /// @brief Output file name which is calculated as
    std::string m_output_file;

    /// @brief Input file descriptor.
    FILE* m_in;

    /// @brief Output file descriptor.
    /// @see https://www.zlib.net/manual.html
    gzFile m_out;

    /// @brief Current compressor state.
    State m_state;

    std::vector<char> m_buf;

    /// @brief Open input and output files.
    ///        If output file already exists, it will be truncated.
    void openFiles();

    /// @brief Compress one block (16 K).
    ///        This method is called repeatedly until all the data is compressed.
    void compressBlock();

    /// @brief Close input and output files.
    void closeFiles();

    /// @brief Remove input file.
    ///        This method is called when compression is completed.
    void removeInputFile();

    /// @brief This method is called when some error has happened.
    ///        Removes uncompleted .gz file.
    void removeOutputFile();

    /// @brief Turn the compressor to its initial state.
    void cleanup();
};

somiLogCompressor::somiLogCompressor() : m_in(nullptr), m_out(nullptr), m_state(State::FILENAME_NOT_SET), m_buf(65536)
{
}

somiLogCompressor::~somiLogCompressor()
{
    cleanup();
}

void somiLogCompressor::setSrcFileName(const std::string& input_file)
{
    cleanup();
    m_input_file = input_file;
    if (!m_input_file.empty())
    {
        m_output_file = m_input_file + ".gz";
        m_state = State::START;
    }
}

somiLogCompressor::Result somiLogCompressor::doCompression()
{
    for (;;)
    {
        switch (m_state)
        {
            case State::START:
            {
                logConsole("Start log file compression %s", m_input_file.c_str());
                openFiles();
                break;
            }
            case State::COMPRESS_BLOCK:
            {
                compressBlock();
                break;
            }
            case State::YIELD:
            {
                m_state = State::COMPRESS_BLOCK;
                return Result::IN_PROGRESS;
            }
            case State::FILENAME_NOT_SET:
            {
                logConsole("File name for compression is not set");
                return Result::FILENAME_NOT_SET;
            }
            case State::CLOSE_FILES:
            {
                closeFiles();
                break;
            }
            case State::REMOVE_INPUT_FILE:
            {
                removeInputFile();
                break;
            }
            case State::COMPLETED:
            {
                logConsole("Completed compressing log file %s", m_input_file.c_str());
                cleanup();
                return Result::COMPLETED;
            }
            case State::ERROR:
            default:
            {
                logConsole("Error compressing log file %s", m_input_file.c_str());
                cancel();
                return Result::ERROR;
            }
        }
    }
}

void somiLogCompressor::cancel()
{
    removeOutputFile();
    cleanup();
}

void somiLogCompressor::cleanup()
{
    if (m_in)
        fclose(m_in);
    if (m_out)
        gzclose(m_out);
    m_in = nullptr;
    m_out = nullptr;
    m_input_file.clear();
    m_output_file.clear();
    m_state = State::FILENAME_NOT_SET;
}

void somiLogCompressor::openFiles()
{
    if (m_input_file.empty())
    {
        logConsole("compressed file name is not set");
        m_state = State::FILENAME_NOT_SET;
        return;
    }

    m_in = fopen(m_input_file.c_str(), "rb");
    if (!m_in)
    {
        logConsole("fopen error: %s", strerror(errno));
        m_state = State::ERROR;
        return;
    }

    m_out = gzopen(m_output_file.c_str(), "wb6");
    if (!m_out)
    {
        logConsole("can't gzopen %s", m_output_file.c_str());
        m_state = State::ERROR;
        return;
    }

    m_state = State::COMPRESS_BLOCK;
}

void somiLogCompressor::compressBlock()
{
    size_t len = fread(&m_buf[0], 1, m_buf.size(), m_in);
    if (ferror(m_in))
    {
        logConsole("fread error: %s", strerror(errno));
        m_state = State::ERROR;
        return;
    }

    if (len == 0)
    {
        m_state = State::CLOSE_FILES;
        return;
    }

    if (gzwrite(m_out, &m_buf[0], static_cast<unsigned int>(len)) != static_cast<int>(len))
    {
        logConsole("gzwrite error: %s", gzerror(m_out, nullptr));
        m_state = State::ERROR;
        return;
    }

    m_state = State::YIELD;
}

void somiLogCompressor::closeFiles()
{
    int close_result = fclose(m_in);
    m_in = nullptr;
    if (close_result != 0)
    {
        logConsole("fclose error: %s", strerror(errno));
        m_state = State::ERROR;
        return;
    }

    close_result = gzclose(m_out);
    m_out = nullptr;
    if (close_result != Z_OK)
    {
        logConsole("%s", "failed gzclose");
        m_state = State::ERROR;
        return;
    }

    m_state = State::REMOVE_INPUT_FILE;
}

void somiLogCompressor::removeInputFile()
{
    if (::unlink(m_input_file.c_str()) != 0)
    {
        logConsole("failed to remove %s", m_input_file.c_str());
        m_state = State::ERROR;
        return;
    }

    m_state = State::COMPLETED;
}

void somiLogCompressor::removeOutputFile()
{
    // Previously called cleanup() clears m_output_file
    // and prevents the resulted .gz from removing here.
    if (!m_output_file.empty() && somi::fsutil::pathExists(m_output_file))
    {
        if (m_out)
        {
            gzclose(m_out);
            m_out = nullptr;
        }
        if (0 == ::unlink(m_output_file.c_str()))
        {
            logConsole("Removed log file %s due to cancelling compression", m_output_file.c_str());
        }
        else
        {
            logConsole("Failed to remove log file %s due to cancelling compression", m_output_file.c_str());
        }
    }
}

// log engine
bool SomiLogStorageInterface::writeMessage([[maybe_unused]] enum_somiLogLevel level,
    [[maybe_unused]] enum_somiLogLevel userFilter,
    [[maybe_unused]] const char* fileName,
    [[maybe_unused]] int lineNo,
    [[maybe_unused]] const tLogMetainfo& metainfo,
    [[maybe_unused]] std::string_view message)
{
    return false;
}

bool SomiLogStorageInterface::writeVAMessage([[maybe_unused]] enum_somiLogLevel level,
    [[maybe_unused]] enum_somiLogLevel userFilter,
    [[maybe_unused]] const char* fileName,
    [[maybe_unused]] int lineNo,
    [[maybe_unused]] const tLogMetainfo& metainfo,
    [[maybe_unused]] const char* format,
    [[maybe_unused]] va_list argptr)
{
    return false;
}

bool SomiLogStorageInterface::writeVMessage(enum_somiLogLevel level,
    enum_somiLogLevel userFilter,
    const char* fileName,
    int lineNo,
    const tLogMetainfo& metainfo,
    const char* format,
    ...)
{
    if (checkFilter(level, userFilter))
    {
        va_list argptr;
        va_start(argptr, format);
        bool bRet = writeVAMessage(level, userFilter, fileName, lineNo, metainfo, format, argptr);
        va_end(argptr);
        return bRet;
    }
    return true;
}

enum_somiLogLevel SomiLogStorageInterface::getFilter() const
{
    return DELL_default;
}

enum_somiLogLevel SomiLogStorageInterface::getSyslogFilter() const
{
    return DELL_default;
}

bool SomiLogStorageInterface::checkFilter(
    [[maybe_unused]] enum_somiLogLevel level, [[maybe_unused]] enum_somiLogLevel userFilter) const
{
    return false;
}

SomiLogStorage::SomiLogStorage(std::string_view module, std::string filename)
: m_module(module)
, m_filename(filename)
, Filter(DELL_default)
, UseFilter(true)
, m_useIndentation(false)
, m_writeTimestamp(true)
, m_writeLevel(true)
, m_writeModule(true)
, m_compressionState(CompressionState::CHECK)
, m_lastFlushTime(getUpTimeSeconds())
, m_compressor(std::make_unique<somiLogCompressor>())
{
    m_syslogFilter = DELL_none;
    m_journald = false;
    m_plaintext = true;
}

SomiLogStorage::~SomiLogStorage(void)
{
    m_compressor->cancel();
    logConsole("Destroying log storage %s", m_module.c_str());
}

bool SomiLogStorage::checkFilter(enum_somiLogLevel level, enum_somiLogLevel userFilter) const
{
    if (!UseFilter)
        return true;

    enum_somiLogLevel filter_ = userFilter == DELL_default ? Filter : userFilter;
    if (filter_ == DELL_default)
    {
        auto factory = somi::log::getFactory();
        if (factory)
            filter_ = factory->getFilter();
        else
            filter_ = DELL_notice;
    }
    return ((level != DELL_none) && (level <= filter_));
}

void SomiLogStorage::rotateLogFile()
{
    if (m_cfg._exclude || m_cfg._size == 0)
    {
        // Rotation is turned off
        return;
    }

    if (!somi::fsutil::pathExists(m_filename, 1 /* only file */))
    {
        return;
    }

    uint64_t file_size;
    if (!somi::fsutil::getFileSize(m_filename, &file_size))
    {
        logConsole("Failed to get size for %s", m_filename.c_str());
        return;
    }

    if (file_size < m_cfg._size)
    {
        // file size is less than the limit
        return;
    }

    time_t now = time(0);
    struct tm t;

#ifdef _MSC_VER
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif

    char date_buff[64];
    const size_t ndate = strftime(date_buff, sizeof(date_buff), "%Y%m%d", &t);
    if (ndate == 0)
    {
        logConsole("Failed strftime");
        return;
    }

    std::vector<somiRotatedFileInfo> rotated_files;

    unsigned long long next_x;

    {
        std::shared_lock locker(m_theLocker);

        loadSortedRotatedFiles(false /*sorted by number from biggest (newest) to smallest (oldest)*/, rotated_files);

        next_x = rotated_files.size() ? rotated_files.front()._number + 1 : 1;

        while (rotated_files.size() && static_cast<ssize_t>(rotated_files.size()) >= m_cfg._rotate_count)
        {
            const char* file_to_remove = rotated_files.back()._file_name.c_str();
            if (m_compressor->getSrcFileName() == file_to_remove
                || m_compressor->getDstFileName() == file_to_remove)  // file is currently compressing?
            {
                m_compressor->cancel();  // it also removes unfinished .gz
                logConsole("File is being compressed %s removed during rotation, max. count = %d",
                    file_to_remove,
                    m_cfg._rotate_count);
            }
            if (somi::fsutil::pathExists(file_to_remove, 1 /* only file */))  // check if file exists
            {
                if (0 == ::unlink(file_to_remove))
                {
                    logConsole("File %s removed during rotation, max. count = %d", file_to_remove, m_cfg._rotate_count);
                }
                else
                {
                    logConsole("Failed to remove %s during rotation, max. count = %d", file_to_remove, m_cfg._rotate_count);
                }
            }
            else
            {
                logConsole("File %s not found during rotation, max. count = %d", file_to_remove, m_cfg._rotate_count);
            }
            rotated_files.pop_back();
        }
    }

    {
        std::unique_lock lock(m_theLocker);

        // time to rotate
        File.reset(nullptr);

        if (m_cfg._rotate_count)
        {
            // try to rename current log file to "rotated"
            std::string full_rotated_filename(somi::fsutil::extractFileName(m_filename, false));
            full_rotated_filename.reserve(full_rotated_filename.size() + ndate + 16);
            full_rotated_filename.append("-");
            full_rotated_filename.append(std::to_string(next_x));
            full_rotated_filename.append("-");
            full_rotated_filename.append(date_buff, ndate);
            full_rotated_filename.append(".log");

            if (somi::fsutil::pathExists(full_rotated_filename)
                || ::rename(m_filename.c_str(), full_rotated_filename.c_str()) != 0)
            {
                logConsole("Failed to rotate (rename) log file %s to %s, size=%" PRIu64 ", rotation threshold=%zu bytes",
                    m_filename.c_str(),
                    full_rotated_filename.c_str(),
                    file_size,
                    m_cfg._size);
            }
            else
            {
                logConsole("Rotated (renamed) log file %s to %s, size=%" PRIu64 ", rotation threshold=%zu bytes",
                    m_filename.c_str(),
                    full_rotated_filename.c_str(),
                    file_size,
                    m_cfg._size);
            }
        }
#ifdef _MSC_VER
        int fd = ::open(m_filename.c_str(), (O_CREAT | O_WRONLY | O_TRUNC));
#else
        int fd = ::open(m_filename.c_str(), (O_CREAT | O_WRONLY | O_TRUNC), (S_IRUSR | S_IWUSR | S_IRGRP) /*file attributes*/);
#endif
        if (fd >= 0)
        {
            ::close(fd);
            logConsole("Truncated or created log file %s", m_filename.c_str());
        }
        else
        {
            logConsole("Failed to truncate or create log file %s", m_filename.c_str());
        }
    }
}

bool SomiLogStorage::compressLogFile()
{
    for (;;)
    {
        switch (m_compressionState)
        {
            case CompressionState::CHECK:
                isCompressionRequired();
                break;
            case CompressionState::GET_FILE_NAME_FOR_COMPRESSION:
                getFileNameForCompression();
                break;
            case CompressionState::COMPRESSION:
                doCompression();
                break;
            case CompressionState::YIELD:
                m_compressionState = CompressionState::COMPRESSION;
                return true;
            case CompressionState::NOTHING_TO_DO:
                m_compressionState = CompressionState::CHECK;
                return false;
            default:
            {
                logConsole("Unexpected state during compression %s, state %d",
                    m_compressor->getSrcFileName().c_str(),
                    static_cast<int>(m_compressionState));
                return false;
            }
        }
    }
    return false;
}

void SomiLogStorage::isCompressionRequired()
{
    m_compressionState = CompressionState::NOTHING_TO_DO;
    if (m_cfg._exclude || m_cfg._compress == SOMI_LOGCOMPRESS_OFF)
    {
        // we don't use compression for this module
        return;
    }

    double allocated_space_percent;
    if (!getAllocatedSpacePercent(allocated_space_percent))
    {
        // error in getAllocatedSpacePercent
        return;
    }

    bool need_cleanup = m_cfg._cleanup != SOMI_CLEANUP_OFF && allocated_space_percent >= static_cast<double>(m_cfg._cleanup);
    bool need_compress = !need_cleanup
        && (m_cfg._compress == 0 ||  // compres==0 means "all"
            allocated_space_percent >= static_cast<double>(m_cfg._compress));
    if (need_compress)
    {
        m_compressionState = CompressionState::GET_FILE_NAME_FOR_COMPRESSION;
    }
}

bool SomiLogStorage::getAllocatedSpacePercent(double& result) const
{
    uint64_t total_bytes, bytes_free;
    if (getAllocatedSpace(total_bytes, bytes_free))
    {
        result = 100.0 * (static_cast<double>(total_bytes - bytes_free) / static_cast<double>(total_bytes));
        return true;
    }
    return false;
}

bool SomiLogStorage::getAllocatedSpace(uint64_t& total_bytes, uint64_t& bytes_free) const
{
    std::string logs_folder = m_filename;
    // log file m_filename can be removed after the previous rotation, use folder path instead.
    somi::fsutil::trimLastPathName(logs_folder);
    if (somi::fsutil::getDiskSizeInfo(logs_folder, &total_bytes, &bytes_free))
    {
        return true;
    }
    logConsole("getAllocatedSpace: logs_folder %s, error [%s]", logs_folder.c_str(), strerror(errno));
    return false;
}

std::string SomiLogStorage::escapeForRegex(const std::string& str)
{
    std::string escaped;
    escaped.reserve(str.size() * 2);
    // see https://blog.robertelder.org/regular-expression-character-escaping/
    const char special_chars[] = { '[', ']', '\\', '^', '*', '+', '?', '{', '}', '|', '(', ')', '$', '.' };
    for (const auto& c : str)
    {
        if (std::find(std::begin(special_chars), std::end(special_chars), c) != std::end(special_chars))
        {
            escaped += '\\';
        }
        escaped += c;
    }
    return escaped;
}

std::regex SomiLogStorage::prepareLogSelectionRegex(const std::string& ext)
{
    return std::regex(escapeForRegex(
                          // get base name of the log file without path and extension, for example 'modules'
                          somi::fsutil::extractFileName(m_filename, true))
        + "\\-(\\d+)\\-\\d{8}\\." + ext + "$");
}

void SomiLogStorage::loadSortedRotatedFiles(bool ascending, std::vector<somiRotatedFileInfo>& rotated_files)
{
    // prepare regex to find rotated files similar to 'module-X-YYYYMMDD.log'
    // it also finds 'module-X-YYYYMMDD.log.gz'
    const auto compare_base_log_or_gz_regex = prepareLogSelectionRegex("log(\\.gz)?");

    // prepare list of already existing "rotated" log files
    std::vector<std::string> files;
    std::string logs_folder = m_filename;

    somi::fsutil::trimLastPathName(logs_folder);
    somi::fsutil::readDirectory(logs_folder, files);

    rotated_files.clear();
    rotated_files.reserve(files.size());

    for (const auto& f : files)
    {
        // select similar to the searched log file
        std::smatch match_log_or_gz;
        if (std::regex_search(f, match_log_or_gz, compare_base_log_or_gz_regex))
        {
            unsigned long long x = std::stoull(
                match_log_or_gz[1].str());  // get the X from 'module-X-YYYYMMDD.log' or 'module-X-YYYYMMDD.log.gz'
            // collect {uncompressed + compressed rotated file path, number} here
            rotated_files.push_back({ logs_folder + std::filesystem::path::preferred_separator + f, x });
        }
    }

    // sort rotated files by X number according to 'ascending' flag
    std::sort(rotated_files.begin(),
        rotated_files.end(),
        [ascending](const auto& a, const auto& b)
        {
            return ascending ? a._number < b._number : a._number > b._number;
        });
}

void SomiLogStorage::cancelCompression()
{
    m_compressor->cancel();
    m_compressionState = CompressionState::NOTHING_TO_DO;
}

void SomiLogStorage::getFileNameForCompression()
{
    std::string file_name;
    if (getOldestRotatedFileNameWithExtension("log", file_name))
    {
        m_compressor->setSrcFileName(file_name);
        m_compressionState = CompressionState::COMPRESSION;
        double allocated_space_percent;
        if (getAllocatedSpacePercent(allocated_space_percent))
        {
            logConsole("Found file %s for compression. Compress threshold=%d%%, partition usage=%.2f%%",
                file_name.c_str(),
                m_cfg._compress,
                allocated_space_percent);
        }
        else
        {
            logConsole("Found file %s for compression. Compress threshold=%d%%, can't get allocated space",
                file_name.c_str(),
                m_cfg._compress);
        }
    }
    else
    {
        m_compressionState = CompressionState::NOTHING_TO_DO;
    }
}

bool SomiLogStorage::getOldestRotatedFileNameWithExtension(const std::string& ext, std::string& file_name)
{
    // prepare list of already existing "rotated" log files
    std::vector<std::string> files;
    std::string logs_folder = m_filename;

    somi::fsutil::trimLastPathName(logs_folder);
    somi::fsutil::readDirectory(logs_folder, files);

    // prepare regex to find rotated files similar to 'module-X-YYYYMMDD.ext'
    const auto compare_base_log_regex = prepareLogSelectionRegex(ext);
    // the minimum value for X part of rotated log name 'module-X-YYYYMMDD.ext' will be here
    unsigned long long min_x = std::numeric_limits<unsigned long long>::max();
    int found_file_index = -1, i = 0;
    for (const auto& f : files)
    {
        // select similar to the searched log file
        std::smatch match;
        if (std::regex_search(f, match, compare_base_log_regex))
        {
            unsigned long long x = std::stoull(match[1].str());  // get the X from 'module-X-YYYYMMDD.ext'
            if (x < min_x)
            {
                // find minimum X and save corresponding file name
                // to oldest_rotated_file
                min_x = x;
                found_file_index = i;
            }
        }
        i++;
    }

    if (found_file_index > -1)
    {
        file_name = logs_folder + std::filesystem::path::preferred_separator + files[static_cast<size_t>(found_file_index)];
        return true;
    }
    return false;
}

void SomiLogStorage::doCompression()
{
    switch (m_compressor->doCompression())
    {
        case somiLogCompressor::Result::IN_PROGRESS:
        {
            m_compressionState = CompressionState::YIELD;
            break;
        }
        case somiLogCompressor::Result::COMPLETED:
        case somiLogCompressor::Result::ERROR:
        case somiLogCompressor::Result::FILENAME_NOT_SET:
        {
            m_compressionState = CompressionState::NOTHING_TO_DO;
            break;
        }
        default:
        {
            logConsole("Unexpected result during compression %s, state %d",
                m_compressor->getSrcFileName().c_str(),
                static_cast<int>(m_compressionState));
            m_compressionState = CompressionState::NOTHING_TO_DO;
        }
    }
}

bool SomiLogStorage::cleanupLogFile()
{
    if (m_cfg._exclude || m_cfg._cleanup == SOMI_CLEANUP_OFF)
        return false;

    double allocated_space_percent;
    if (!getAllocatedSpacePercent(allocated_space_percent))
    {
        logConsole("Failed to get allocated space");
        return false;
    }
    if (allocated_space_percent < static_cast<double>(m_cfg._cleanup))
    {
        return false;
    }

    std::vector<somiRotatedFileInfo> files;
    loadSortedRotatedFiles(true, files);
    if (files.empty())
    {
        return false;
    }

    auto f = files.front();  // get rotated oldest file
    if (m_compressor->getSrcFileName() == f._file_name || m_compressor->getDstFileName() == f._file_name)
    {
        logConsole("Cancel compression of %s - this file is being removed", f._file_name.c_str());
        m_compressor->cancel();  // output .gz file is removed when cancel(), source .log file is not removed here.
    }
    if (somi::fsutil::pathExists(f._file_name, 1 /* only file */))  // check if file exists
    {
        if (0 == ::unlink(f._file_name.c_str()))
        {
            logConsole("Removed file %s, priority %d, cleanup threshold=%d%%, partition usage=%.2f%%",
                f._file_name.c_str(),
                m_cfg._priority,
                m_cfg._cleanup,
                allocated_space_percent);
            return true;
        }
        else
        {
            logConsole("Failed to remove file %s, priority %d, cleanup threshold=%d%%, partition usage=%.2f%%",
                f._file_name.c_str(),
                m_cfg._priority,
                m_cfg._cleanup,
                allocated_space_percent);
        }
    }
    else
    {
        logConsole("File %s not found during cleanup, priority %d, cleanup threshold=%d%%, partition usage=%.2f%%",
            f._file_name.c_str(),
            m_cfg._priority,
            m_cfg._cleanup,
            allocated_space_percent);
    }
    return false;
}

int SomiLogStorage::flush(uint64_t t)
{
    if (m_cfg._flush == 0)
    {
        return -1; /* buffering is disabled, return -1*/
    }

    auto seconds_since_last_flush = t - m_lastFlushTime;
    if (seconds_since_last_flush >= m_cfg._flush)
    {
        // m_lastFlushTime is modified and read only here in rotation thread context.
        // We don't need any synchronization for that.
        m_lastFlushTime = t;
        seconds_since_last_flush = 0;
        std::shared_lock locker(m_theLocker);
        if (File)
        {
            fflush(*File);
        }
    }
    return static_cast<int>(m_cfg._flush - seconds_since_last_flush);
}

void SomiLogStorage::writeMessage(std::string& str,
    const tLogMetainfo& metainfo,
    std::string_view message,
    unsigned int indent,
    const char* fileName,
    int lineNo) const
{
    size_t pos = str.length();

    for (const auto& s : metainfo)
    {
        if (s.first.length())
        {
            if (s.first[0] == '-')
            {
                // do not print tags beginning with "-"
            }
            else
            {
                if (str.length())
                    str += ", ";
                str += s.first + ": " + s.second;
            }
        }
        else
        {
            if (str.length())
                str += ", ";
            str += s.second;
        }
    }

    if (fileName)
    {
        if (str.length())
            str += ", ";
        str += std::string{ "(" } + fileName + ":" + std::to_string(lineNo) + ")";
    }

    if (message.length())
    {
        if (str.length())
            str += ", ";

        str += message;

        if (m_useIndentation && indent)
        {
            while (((pos = (str.find('\n', pos))) != std::string::npos))
                str.insert(++pos, std::string(indent, ' '));
        }
    }
}

bool SomiLogStorage::writeMessage(enum_somiLogLevel level,
    enum_somiLogLevel userFilter,
    const char* fileName,
    int lineNo,
    const tLogMetainfo& metainfo,
    std::string_view message)
{
    if (checkFilter(level, userFilter))
    {
        std::string str;

#ifdef HAVE_SYSLOG
        auto syslogFilter = getSyslogFilter();
#else
        auto syslogFilter = DELL_none;
#endif

#if defined(HAVE_LIBSYSTEMD)
        if (m_plaintext || syslogFilter >= level || m_journald)
#else
        if (m_plaintext || syslogFilter >= level)
#endif
            writeMessage(str, metainfo, message, 0, fileName, lineNo);

        if (m_plaintext || syslogFilter >= level)
        {
            if (m_plaintext)
            {
                writeFile(level, userFilter, false, str);
            }
#ifdef HAVE_SYSLOG
            if (syslogFilter >= level)
            {
                syslog(level, "%s", str.c_str());
            }
#endif
        }
#if defined(HAVE_LIBSYSTEMD)
        if (m_journald)
        {
            std::vector<std::string> ios;
            std::vector<struct iovec> iov;

            ios.emplace_back("PRIORITY=" + std::to_string(level));
            iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });

            if (str.length())
            {
                ios.emplace_back("MESSAGE=" + str);
                iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });
            }

            ios.emplace_back("SYSLOG_IDENTIFIER=somid." + m_module);
            iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });

            if (fileName)
            {
                ios.emplace_back(std::string{ "CODE_FILE=" } + fileName);
                iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });

                ios.emplace_back("CODE_LINE=" + std::to_string(lineNo));
                iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });
            }

            for (const auto& i : metainfo)
            {
                if (i.first.length())
                {
                    if (i.first[0] == '-')
                    {
                        ios.emplace_back(i.first.substr(1) + "=" + i.second);
                    }
                    else
                        ios.emplace_back(i.first + "=" + i.second);
                    iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });
                }
            }

            sd_journal_sendv(&iov.front(), static_cast<int>(iov.size()));
        }
#endif
    }
    return true;
}

bool SomiLogStorage::writeVAMessage(enum_somiLogLevel level,
    enum_somiLogLevel userFilter,
    const char* fileName,
    int lineNo,
    const tLogMetainfo& metainfo,
    const char* format,
    va_list argptr)
{
    bool bRet = true;
    if (checkFilter(level, userFilter))
    {
        std::string str;

#ifdef HAVE_SYSLOG
        auto syslogFilter = getSyslogFilter();
#else
        auto syslogFilter = DELL_none;
#endif

#if defined(HAVE_LIBSYSTEMD)
        if (m_plaintext || syslogFilter >= level || m_journald)
#else
        if (m_plaintext || syslogFilter >= level)
#endif
        {
            char buf[65535];
            int num_printf_chars = std::vsnprintf(buf, sizeof(buf), format, argptr);
            if (num_printf_chars >= 0)
            {
                writeMessage(str,
                    metainfo,
                    std::string_view{ buf, std::min(static_cast<size_t>(num_printf_chars), sizeof(buf) - 1) },
                    0,
                    fileName,
                    lineNo);
            }
        }

        if (m_plaintext || syslogFilter >= level)
        {
            writeFile(level, userFilter, false, str);

#ifdef HAVE_SYSLOG
            if (syslogFilter >= level)
            {
                syslog(level, "%s", str.c_str());
            }
#endif
        }

#if defined(HAVE_LIBSYSTEMD)
        if (m_journald)
        {
            std::vector<std::string> ios;
            std::vector<struct iovec> iov;

            ios.emplace_back("PRIORITY=" + std::to_string(level));
            iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });

            if (str.length())
            {
                ios.emplace_back("MESSAGE=" + str);
                iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });
            }

            ios.emplace_back("SYSLOG_IDENTIFIER=somid." + m_module);
            iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });

            if (fileName)
            {
                ios.emplace_back(std::string{ "CODE_FILE=" } + fileName);
                iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });

                ios.emplace_back("CODE_LINE=" + std::to_string(lineNo));
                iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });
            }

            for (const auto& i : metainfo)
            {
                if (i.first.length())
                {
                    if (i.first[0] == '-')
                    {
                        ios.emplace_back(i.first.substr(1) + "=" + i.second);
                    }
                    else
                        ios.emplace_back(i.first + "=" + i.second);
                    iov.emplace_back(iovec{ reinterpret_cast<void*>(ios.back().data()), ios.back().length() });
                }
            }

            sd_journal_sendv(&iov.front(), static_cast<int>(iov.size()));
        }
#endif
    }
    return bRet;
}

bool SomiLogStorage::setFilter(enum_somiLogLevel filter)
{
    if (filter < DELL_default || filter > DELL_debug)
        return false;

    Filter = filter;

    return true;
}

enum_somiLogLevel SomiLogStorage::getFilter() const
{
    if (Filter != DELL_default)
        return Filter;

    enum_somiLogLevel filter_ = DELL_default;

    auto factory = somi::log::getFactory();
    if (factory)
        filter_ = factory->getFilter();

    return filter_;
}

void SomiLogStorage::setSyslogFilter(enum_somiLogLevel filter)
{
    m_syslogFilter = filter;
}

enum_somiLogLevel SomiLogStorage::getSyslogFilter() const
{
    if (m_syslogFilter != DELL_default)
        return m_syslogFilter;

    enum_somiLogLevel filter_ = DELL_default;

    auto factory = somi::log::getFactory();
    if (factory)
        filter_ = factory->getSyslogFilter();

    return filter_;
}

bool SomiLogStorage::writeFile(
    enum_somiLogLevel level, enum_somiLogLevel userFilter, bool filterMessage, std::string_view message)
{
    using namespace std::string_view_literals;

    if (!filterMessage || checkFilter(level, userFilter))
    {
        std::string vbuf;

        vbuf.reserve(message.length() + (m_writeTimestamp ? 128 : 0) + (m_writeLevel ? 16 : 0)
            + (m_writeModule ? (m_module.length() + 16) : 0));

        if (m_writeTimestamp)
        {
            uint64_t good_now = getTimeMilliseconds();
            time_t now = static_cast<time_t>(good_now / 1000);
            unsigned int short_now = static_cast<unsigned int>(good_now % 1000);

            vbuf.resize(128);

#ifdef _MSC_VER
            struct tm t;
            localtime_s(&t, &now);
            int printed = snprintf(vbuf.data(),
                vbuf.length() - 1,
                "%04d-%02d-%02d %02d:%02d:%02d.%u",
                t.tm_year + 1900,
                t.tm_mon + 1,
                t.tm_mday,
                t.tm_hour,
                t.tm_min,
                t.tm_sec,
                short_now);
#else
            struct tm t;
            localtime_r(&now, &t);
            int printed = snprintf(vbuf.data(),
                vbuf.length() - 1,
                "%04d-%02d-%02d %02d:%02d:%02d.%u",
                t.tm_year + 1900,
                t.tm_mon + 1,
                t.tm_mday,
                t.tm_hour,
                t.tm_min,
                t.tm_sec,
                short_now);
#endif
            if (printed < 0)
                return false;

            vbuf.resize(static_cast<size_t>(printed));
        }

        if (m_writeLevel)
        {
            if (m_writeTimestamp)
                vbuf.append(", "sv);

            vbuf.append("Level: "sv);

            switch (level)
            {
                case DELL_audit:
                    vbuf.append("AUDIT"sv);
                    break;
                case DELL_warning:
                    vbuf.append("WARNING"sv);
                    break;
                case DELL_error:
                    vbuf.append("ERROR"sv);
                    break;
                case DELL_debug:
                    vbuf.append("DEBUG"sv);
                    break;
                case DELL_notice:
                    vbuf.append("NOTICE"sv);
                    break;
                default:
                    vbuf.append("INFO"sv);
            }
        }

        if (m_writeModule)
        {
            if (m_module.length())
            {
                if (m_writeTimestamp || m_writeLevel)
                    vbuf.append(", "sv);
                vbuf.append("Module: "sv);
                vbuf.append(m_module);
            }
        }

        if (m_writeTimestamp || m_writeLevel || m_writeModule)
            vbuf.append(", "sv);

        vbuf.append(message);
        vbuf.append("\n"sv);

        {
            std::shared_lock locker(m_theLocker);

            if (File == nullptr)
            {
                locker.unlock();
                {
                    std::unique_lock locker2(m_theLocker);

                    std::string logs_folder = m_filename;
                    somi::fsutil::makeDirectory(somi::fsutil::trimLastPathName(logs_folder));
                    FILE* f = fopen(m_filename.c_str(), "a");
                    if (!f)
                    {
                        logConsole("fopen error: %s", strerror(errno));
                        return false;
                    }
                    logConsole("Opened log file %s", m_filename.c_str());
                    File = std::make_unique<FILEWrapper>(f, m_filename);
                }
                locker.lock();
            }

            if (fwrite(vbuf.c_str(), vbuf.length(), 1, *File) < 1)
            {
                logConsole("Failed to write to log file %s", m_filename.c_str());
            }

            if (m_cfg._flush == 0)
            {
                fflush(*File);
            }
        }
    }

    return true;
}

SomiLogStorage::FILEWrapper::FILEWrapper(FILE* f, const std::string& fname) : m_file(f), m_file_name(fname)
{
}

SomiLogStorage::FILEWrapper::~FILEWrapper()
{
    if (m_file)
    {
        if (0 != fclose(m_file))
        {
            logConsole("File %s close error: %s", m_file_name.c_str(), strerror(errno));
        }
        else
        {
            logConsole("Closed log file %s", m_file_name.c_str());
        }
    }
}

SomiLogStorage::FILEWrapper::operator FILE*() const
{
    return m_file;
}

SomiLogStorage::FILEWrapper::operator bool() const
{
    return m_file != nullptr;
}


// SomiLogger

SomiLogger::SomiLogger(SomiLogStorageInterface* lsi)
{
    m_log = lsi;
    m_logFilter = DELL_default;
}

SomiLogger::SomiLogger(SomiLogStorageFactory* factory, std::string module)
{
    if (factory)
        m_log = factory->getLogStorage(module);
    //    m_logFilter = m_log->getFilter();
    m_logFilter = DELL_default;
}

void SomiLogger::extLOG(enum_somiLogLevel level, const char* fileName, int lineNo, std::string_view msg)
{
    if (m_log)
    {
        m_log->writeMessage(level, getLogFilter(), fileName, lineNo, getLogMetainfo(), msg);
    }
}

void SomiLogger::extVLOG(enum_somiLogLevel level, const char* fileName, int lineNo, const char* fmt, ...)
{
    va_list argptr;
    va_start(argptr, fmt);

    if (m_log)
    {
        m_log->writeVAMessage(level, getLogFilter(), fileName, lineNo, getLogMetainfo(), fmt, argptr);
    }

    va_end(argptr);
}

void SomiLogger::chainLog(SomiLogger* object) const
{
    if (!object)
        return;

    for (const auto& i : m_logMetainfo)
    {
        object->m_logMetainfo.try_emplace(i.first, i.second);
    }

    object->setLogFilter(m_logFilter);
    object->setLogStorage(m_log);
}

uint64_t SomiLogger::getLogChainId() const
{
    auto it = m_logMetainfo.find("CID");
    if (it == m_logMetainfo.end())
        return 0;
    return std::stoull(it->second);
}

void SomiLogger::setLogChainId(uint64_t id)
{
    m_logMetainfo["CID"] = std::to_string(id);
}

void SomiLogger::setLogMetainfo(const tLogMetainfo& prefix)
{
    m_logMetainfo = prefix;
}

void SomiLogger::addLogMetainfo(const std::string name, const std::string value)
{
    m_logMetainfo[name] = value;
}

std::string SomiLogger::getLogPrefix() const
{
    std::string str;

    for (const auto& s : m_logMetainfo)
    {
        if (str.length())
            str += ", ";
        if (s.first.length())
            str += s.first + "=" + s.second;
        else
            str += s.second;
    }

    return str;
}

void SomiLogger::setLogPrefix(const std::string prefix)
{
    addLogMetainfo("", prefix);
}

const tLogMetainfo SomiLogger::unitedMetaInfo(const tLogMetainfo& metainfo) const
{
    tLogMetainfo m = m_logMetainfo;

    for (const auto& i : metainfo)
    {
        m[i.first] = i.second;
    }

    return m;
}

bool SomiLogger::checkLevelVerbosity(enum_somiLogLevel level) const
{
    return m_log ? m_log->checkFilter(level, getLogFilter()) : false;
}

enum_somiLogLevel SomiLogger::getLogFilter() const
{
    if (m_logFilter != DELL_default)
        return m_logFilter;

    enum_somiLogLevel filter_ = DELL_default;

    if (m_log)
        filter_ = m_log->getFilter();

    if (filter_ != DELL_default)
        return filter_;

    auto factory = somi::log::getFactory();
    if (factory)
        filter_ = factory->getFilter();

    return filter_;
}

// log factory
SomiLogStorageFactory::SomiLogStorageFactory(std::string path, size_t max_log_size, unsigned int rotate_count)
: somi::parallel::worker(0)
, m_path(path)
, m_default_module_config(max_log_size, rotate_count)
{
    m_filter = DELL_notice;
    m_syslog_filter = DELL_none;
    m_plain_text = true;
    m_journald = false;
}

bool SomiLogStorageFactory::open(std::string conf_file_name)
{
    bool is_read_config_ok = readConfig(conf_file_name);
    for (const auto& cfg : m_modules_config)  // iterate over all modules from config
    {
        if (cfg.first != "*")  // skip '*' pseudo-module with default config.
        {
            getLogStorage(cfg.first, true);
        }
    }
    return is_read_config_ok;
}

/*
---
logrotate:
  size: 100M
  rotate: 2

  modules:
    dicom_handler:
      size: 50M
      rotate: 5
    storages:
      size: 10M
      rotate: 3
*/

bool SomiLogStorageFactory::readConfig(std::string file_name)
{
    m_modules_config.clear();
    SomiLogModuleConfig gconf(m_default_module_config);
    m_modules_config["*"] = gconf;

#if defined(ENABLE_LOGFACTORY_CONFIG)
    // helper lambda
    auto parseLogrotateConfigNode = [](YAML::Node node, SomiLogModuleConfig& conf)
    {
        if (!node.IsMap())
            return;

        if (node["size"])
        {
            try
            {
                std::string str = node["size"].as<std::string>();

                if (str.length())
                {
                    switch (std::toupper(str.back()))
                    {
                        case 'K':
                            conf._size = std::stoul(str.substr(0, str.length() - 1)) * 1024;
                            break;
                        case 'M':
                            conf._size = std::stoul(str.substr(0, str.length() - 1)) * 1024 * 1024;
                            break;
                        case 'G':
                            conf._size = std::stoul(str.substr(0, str.length() - 1)) * 1024 * 1024 * 1024;
                            break;
                        default:  // for bytes take the whole string
                            conf._size = std::stoul(str);
                    }
                }
            }
            catch (...)
            {
            }
        }

        if (node["rotate"])
        {
            int n = node["rotate"].as<int>();

            if (n < 0)
            {
                conf._rotate_count = 0;
            }
            else
            {
                conf._rotate_count = static_cast<unsigned int>(n);
            }
        }

        if (node["compress"])
        {
            if (node["compress"].as<std::string>() == "all")
                conf._compress = 0;
            else
            {
                int n = node["compress"].as<int>();
                if (n >= 0 && n <= 100)
                {
                    conf._compress = n;
                }
            }
        }

        if (node["priority"])
        {
            int n = node["priority"].as<int>();
            if (n >= 0 && n <= 100)
            {
                conf._priority = static_cast<unsigned int>(n);
            }
        }

        if (node["cleanup"])
        {
            int n = node["cleanup"].as<int>();
            if (n >= 0 && n <= 100)
            {
                conf._cleanup = n;
            }
        }

        if (node["flush"])
        {
            int n = node["flush"].as<int>();
            if (n >= 0 && n <= SOMI_LOGFLUSH_INTERVAL_MAX)
            {
                conf._flush = static_cast<unsigned int>(n);
            }
        }

        if (node["exclude"])
        {
            std::string str = node["exclude"].as<std::string>();
            conf._exclude = (str == "yes");
        }
    };

    try
    {
        YAML::Node config = YAML::LoadFile(file_name);

        const auto logrotate = config["logrotate"];
        if (logrotate)
        {
            parseLogrotateConfigNode(logrotate, gconf);
            m_modules_config["*"] = gconf;

            const auto modules = logrotate["modules"];
            if (modules)
            {
                for (YAML::const_iterator it = modules.begin(); it != modules.end(); ++it)
                {
                    SomiLogModuleConfig conf = gconf;
                    parseLogrotateConfigNode(it->second, conf);
                    m_modules_config[it->first.as<std::string>()] = conf;
                }
            }
        }
    }
    catch (const std::exception& e)
    {
        logConsole("Exception in YAML parser: %s", e.what());
        return false;
    }
    return true;
#else
    return false;
#endif
}

void SomiLogStorageFactory::run()
{
    using namespace std::chrono_literals;
    std::chrono::time_point<std::chrono::steady_clock> rotatation_time{ 0ns }, flush_time{ 0ns }, compression_time{ 0ns };
    bool compression_is_active = false;

    while (!cancelled())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(compression_is_active ? 10 : 1000));
#ifdef ENABLE_LOGFACTORY_CONFIG
        auto t = std::chrono::steady_clock::now();

        if (t >= flush_time)
        {
            int time_to_next_flush = flushLogs();
            flush_time = t + std::chrono::seconds(time_to_next_flush);
        }

        if (t >= rotatation_time)
        {
            rotateLogs();
            cleanupLogs();
            rotatation_time = t + 30s;
        }

        if (compression_is_active || t >= compression_time)
        {
            compression_is_active = compressLogs();
            compression_time = t + 30s;
        }
#endif
    }
#ifdef ENABLE_LOGFACTORY_CONFIG
    cancelCompression();
#endif
}

SomiLogStorageFactory::~SomiLogStorageFactory(void)
{
    std::unique_lock locker(m_theLocker);
    m_storages.clear();
}

void SomiLogStorageFactory::rotateLogs()
{
    std::shared_lock locker(m_theLocker);
    for (const auto& l : m_storages)
    {
        l->rotateLogFile();
    }
}

bool SomiLogStorageFactory::compressLogs()
{
    std::shared_lock locker(m_theLocker);

    if (m_storages.empty())
        return false;

    // sort storages according to their cleanup/rotate priorities
    std::vector<SomiLogStorage*> sorted_storages;
    getSortedStoragesByPriority(sorted_storages);

    // есть информация о модуле компрессия для которого уже началась?
    if (!m_lastCompressedModule.empty())
    {
        // да, ищем и продолжаем процесс
        for (const auto& l : sorted_storages)
        {
            if (l->getModuleName() == m_lastCompressedModule)
            {
                if (l->compressLogFile())
                {
                    // возвращаем признак того что компрессия идёт
                    return true;
                }
                // процесс завершился
                break;
            }
        }
        // модуль не найден или процесс закончен, переходим к обычному обходу
        m_lastCompressedModule.clear();
    }

    // обходим все модули и предлагаем им подумать - нужно ли начать сжатие даннных
    for (const auto& l : sorted_storages)
    {
        if (l->compressLogFile())
        {
            // модуль начал сжатие, запомним это
            m_lastCompressedModule = l->getModuleName();
            return true;
        }
    }

    // процесса компрессии не началось
    return false;
}

void SomiLogStorageFactory::cancelCompression()
{
    std::shared_lock locker(m_theLocker);

    for (auto& l : m_storages)
    {
        l->cancelCompression();
    }
}

void SomiLogStorageFactory::cleanupLogs()
{
    std::shared_lock locker(m_theLocker);
    // sort storages according to their cleanup/rotate priorities
    std::vector<SomiLogStorage*> sorted_storages;
    getSortedStoragesByPriority(sorted_storages);
    bool cleanup_performed;  // Flag to repeat the cleanup process until no more files can be removed.
    do
    {
        cleanup_performed = false;
        // Iterate over all storages and perform cleanup for each of them.
        // cppcheck-suppress knownEmptyContainer
        for (auto l : sorted_storages)
        {
            // Try to remove one 'oldest' rotated log file in a specific module (log storage).
            if (l->cleanupLogFile())
            {
                // Set cleanup_performed to true to repeat the cleanup process until no more files can be removed.
                cleanup_performed = true;
            }
        }
    } while (cleanup_performed);  // Repeat the cleanup process until no more files can be removed.
}

int SomiLogStorageFactory::flushLogs()
{
    std::shared_lock locker(m_theLocker);
    int result = SOMI_LOGFLUSH_INTERVAL_MAX;
    const auto t = getUpTimeSeconds();
    for (const auto& l : m_storages)
    {
        auto seconds_to_next_flush = l->flush(t);
        // Find the minimum time left to flush, skip storages with flush interval == -1
        // besause they don't use buffering at all.
        if (seconds_to_next_flush > -1 /* buffering enabled */ && seconds_to_next_flush < result)
        {
            result = seconds_to_next_flush;
        }
    }
    return result;
}

SomiLogModuleConfig SomiLogStorageFactory::getConfig(const std::string& module_name)
{
    const auto& mit = m_modules_config.find(module_name);
    if (mit != m_modules_config.end())
        return mit->second;

    const auto& git = m_modules_config.find("*");
    if (git != m_modules_config.end())
        return git->second;

    return m_default_module_config;
}

void SomiLogStorageFactory::getSortedStoragesByPriority(std::vector<SomiLogStorage*>& sorted_storages) const
{
    // m_storages is already locked !

    // Copy all storages to sorted_storages vector.
    std::transform(m_storages.cbegin(),
        m_storages.cend(),
        std::back_inserter(sorted_storages),
        [](const auto& p) -> auto
        {
            return p.get();
        });

    // Sort storages according to their cleanup/rotate priorities.
    std::sort(sorted_storages.begin(),
        sorted_storages.end(),
        [](auto a, auto b)
        {
            return a->getConfig()._priority < b->getConfig()._priority;
        });
}

void SomiLogStorageFactory::redirectModule(std::string name)
{
    m_redirect_module = name;
}

SomiLogStorage* SomiLogStorageFactory::getLogStorage(std::string_view module, bool create)
{
    {
        std::shared_lock locker(m_theLocker);

        if (m_redirect_module.length())
            module = m_redirect_module;

        auto find_it = std::find_if(m_storages.cbegin(),
            m_storages.cend(),
            [&module](const auto& n) -> auto
            {
                return n->getModuleName() == module;
            });

        if (find_it != m_storages.cend())
        {
            return find_it->get();
        }

        if (!create)
            return nullptr;
    }

    SomiLogStorage* log = nullptr;

    {
        std::unique_lock locker(m_theLocker);

        // make sure situation did not change
        auto find_it = std::find_if(m_storages.cbegin(),
            m_storages.cend(),
            [&module](const auto& n) -> auto
            {
                return n->getModuleName() == module;
            });

        if (find_it != m_storages.cend())
        {
            return find_it->get();
        }

        logConsole("Creating log storage %.*s", SOMI_FMT_SV(module));
        std::string pathFmt = m_path + somi::strutil::toLower(module) + ".log";

        log = new SomiLogStorage(module, pathFmt);

        // log->setFilter(m_filter);
        // log->setSyslogFilter(m_syslog_filter);

        log->setWritePlainLogs(m_plain_text);
        log->setConfig(getConfig(std::string{ module }));
        log->setWriteSystemdLogs(m_journald);

        m_storages.emplace_back(log);
    }

    return log;
}

void SomiLogStorageFactory::closeLogStorage(std::string_view module)
{
    std::unique_lock locker(m_theLocker);

    auto first = m_storages.begin();
    auto last = m_storages.end();

    while (first != last)
    {
        if ((*first)->getModuleName() == module)
        {
            m_storages.erase(first);
            break;
        }
        first++;
    }
}

bool SomiLogStorageFactory::writeMessage(const char* module, enum_somiLogLevel level, std::string_view message)
{
    SomiLogStorage* log = getLogStorage(module);

    if (log)
        return log->writeMessage(level, DELL_default, NULL, 0, {}, message);

    return false;
}

bool SomiLogStorageFactory::setFilter(enum_somiLogLevel filter)
{
    if (filter <= DELL_default || filter > DELL_debug)
        return false;

    m_filter = filter;

    return true;
}

enum_somiLogLevel SomiLogStorageFactory::getFilter() const
{
    return m_filter;
}

void SomiLogStorageFactory::setSyslogFilter(enum_somiLogLevel filter)
{
    m_syslog_filter = filter;
}

enum_somiLogLevel SomiLogStorageFactory::getSyslogFilter() const
{
    return m_syslog_filter;
}

void SomiLogStorageFactory::setWritePlainLogs(bool value)
{
    m_plain_text = value;

    std::shared_lock locker(m_theLocker);

    auto first = m_storages.begin();
    auto last = m_storages.end();

    while (first != last)
    {
        (*first)->setWritePlainLogs(m_plain_text);

        first++;
    }
}

void SomiLogStorageFactory::setWriteSystemdLogs(bool value)
{
    m_journald = value;

    std::shared_lock locker(m_theLocker);

    auto first = m_storages.begin();
    auto last = m_storages.end();

    while (first != last)
    {
        (*first)->setWriteSystemdLogs(m_journald);

        first++;
    }
}
