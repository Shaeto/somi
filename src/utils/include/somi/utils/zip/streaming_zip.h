#ifndef NSSOMI_STREAMING_ZIP_H
#define NSSOMI_STREAMING_ZIP_H

#include <somi/utils/zip/zip_stream_wrapper.h>

#include <fstream>
#include <unordered_set>
#include <memory>

// todo: implement encryption
class SomiStreamingZip
{
public:
    /// @brief ZIP stream state.
    enum class ZStreamState
    {
        /// @brief The stream is ready for reading or writing. Wnen reading, the stream is ready to read the next block.
        Continue,

        /// @brief Source compressed stream read error. In most cases it means that the stream is corrupted.
        ReadError,

        /// @brief Error during inflating. In most cases it means that the stream doesn't contain a valid ZIP archive.
        DecompressError,

        /// @brief Illegal state. For example, the stream is not opened.
        IllegalState,

        /// @brief Error when checking the CRC32.
        CRCError,

        /// @brief End of stream. The stream has been completely read and processed.
        EndOfStream
    };

    /**
     * @brief Create a new ZIP archive.
     * @param w I/O Stream wrapper to read and write the ZIP archive.
     */
    SomiStreamingZip(std::unique_ptr<SomiZipStreamWrapper> w);
    SomiStreamingZip(std::iostream& iostr);
    SomiStreamingZip() = delete;
    SomiStreamingZip(const SomiStreamingZip&) = delete;
    SomiStreamingZip& operator=(const SomiStreamingZip&) = delete;
    SomiStreamingZip(SomiStreamingZip&&) = delete;
    SomiStreamingZip& operator=(SomiStreamingZip&&) = delete;

    ~SomiStreamingZip();

    /**
     * @brief Open the ZIP archive entry (compressed file) for reading.
     * @param entry_name Name of the entry to open.
     * @return true if the entry has been opened successfully.
     */
    bool openEntryForReading(const std::string& entry_name);

    /**
     * @brief Get entry uncompressed size.
     * @param size (output) On return the entry uncompressed size.
     * @return true if the entry has been opened successfully.
     */
    bool getReadingEntryUncompressedSize(size_t& size);

    /**
     * @brief Close the entry opened for reading.
     */
    void closeReadingEntry();

    /**
     * @brief Read the next block of data from the opened entry.
     * @param dst Pointer to the buffer for storing the read data.
     * @param count (input) Size of the buffer. (output) On return the actual size of data read.
     * @return ZIP stream state.
     */
    ZStreamState readEntry(uint8_t* dst, size_t& count);

    /**
     * @brief Open the ZIP archive entry (compressed file) for writing.
     * @param entry_name Name of the entry to open.
     * @return true if the entry has been opened successfully.
     */
    bool addHeader(const std::string& entry_name);

    /**
     * @brief Write the next block of data to the opened entry.
     * @param src Pointer to the buffer with data to write.
     * @param count Size of the buffer.
     * @return true if the data has been written successfully.
     */
    bool addBody(const uint8_t* src, size_t count);

    /**
     * @brief Close the entry opened for writing.
     */
    bool addFooter();

    /**
     * @brief Add a central directory to the end of ZIP archive.
     */
    bool addCentralDirectory();

    /**
     * @brief Read the central directory from the end of ZIP archive.
     */
    bool readCentralDirectory();

    /**
     * @brief Mark the entry as unavailable.
     */
    bool markEntryUnavailable(const std::string& entry_name);

    /**
     * @brief Get the list of filenames from the central directory.
     */
    void getFilenamesFromCentralDirectory(std::unordered_set<std::string>& entry_names) const;

    /**
     * @brief Check if the entry exists in the central directory.
     */
    bool isEntryExists(const std::string& entry_name);

private:
    static const size_t CHUNK_SIZE = 16384;
    std::unique_ptr<SomiZipStreamWrapper> m_iostr;
    uint8_t m_iobuff[CHUNK_SIZE];

    /// @brief Pointers to z_stream, the ZIP stream descriptors.
    void *m_z_stream_out = nullptr, *m_z_stream_in = nullptr;

    /// @brief Pointer to the data to create a local header.
    void* m_crc32 = nullptr;

    /// @brief Pointer to the data to create a central directory at the end of ZIP archive.
    void* m_cdr = nullptr;

    /// @brief Pointer to the currently opened (for reading) central directory entry.
    void* m_opened_entry = nullptr;

    /**
     * @brief Write the next block of data to the ZIP archive.
     * @param src Pointer to the buffer with data to write.
     * @param count Size of the buffer.
     * @return true if the data has been written successfully.
     */
    bool compressBlock(const uint8_t* src, size_t count);

    /**
     * @brief Read the next block of data from the ZIP archive.
     * @param dst Pointer to the buffer for storing the read data.
     * @param count (input) Size of the buffer. (output) On return the actual size of data read.
     * @return ZIP stream state.
     */
    ZStreamState decompressBlock(uint8_t* dst, size_t& count);

    /**
     * @brief Find the entry in the central directory.
     * @param entry_name Name of the entry to find.
     * @return Pointer to the entry or nullptr if the entry is not found.
     */
    void* findEntry(const std::string& entry_name);
};

#endif