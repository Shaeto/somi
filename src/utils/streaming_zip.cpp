#include <string.h>
#include <zlib.h>
#include <somi/utils/zip/streaming_zip.h>
#include <somi/utils/zip/ziputil.h>
#include <somi/crypto/crchash.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/types.h>
#include <time.h>
#include <zconf.h>
#include <somi/utils/zip/zip_stream_wrapper.h>
#include <fstream>
#include <algorithm>
#include <unordered_set>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// SomiZipIOStreamWrapper declaration
class SomiZipIOStreamWrapper : public SomiZipStreamWrapper
{
public:
    SomiZipIOStreamWrapper(std::iostream& iostr);
    bool good() override;
    ssize_t gcount() const override;
    SomiZipStreamWrapper& write(const char* s, size_t n) override;
    SomiZipStreamWrapper& seekp(ssize_t off, SeekDir dir) override;
    ssize_t tellp() override;
    SomiZipStreamWrapper& read(char* s, size_t n) override;
    SomiZipStreamWrapper& seekg(ssize_t off, SeekDir dir) override;
    ssize_t tellg() override;
    ~SomiZipIOStreamWrapper() override;

private:
    std::iostream& m_iostr;
    std::ios::seekdir toSeekdir(SeekDir sd);
};

// SomiZipIOStreamWrapper implementation

SomiZipIOStreamWrapper::SomiZipIOStreamWrapper(std::iostream& iostr) : m_iostr(iostr)
{
}

bool SomiZipIOStreamWrapper::good()
{
    return m_iostr.good();
}

ssize_t SomiZipIOStreamWrapper::gcount() const
{
    return m_iostr.gcount();
}

SomiZipStreamWrapper& SomiZipIOStreamWrapper::write(const char* s, size_t n)
{
    m_iostr.write(s, static_cast<std::streamsize>(n));
    return *this;
}

SomiZipStreamWrapper& SomiZipIOStreamWrapper::seekp(ssize_t off, SeekDir dir)
{
    m_iostr.seekp(off, toSeekdir(dir));
    return *this;
}

ssize_t SomiZipIOStreamWrapper::tellp()
{
    return m_iostr.tellp();
}

SomiZipStreamWrapper& SomiZipIOStreamWrapper::read(char* s, size_t n)
{
    m_iostr.read(s, static_cast<std::streamsize>(n));
    return *this;
}

SomiZipStreamWrapper& SomiZipIOStreamWrapper::seekg(ssize_t off, SeekDir dir)
{
    m_iostr.seekg(off, toSeekdir(dir));
    return *this;
}

ssize_t SomiZipIOStreamWrapper::tellg()
{
    return m_iostr.tellg();
}

SomiZipIOStreamWrapper::~SomiZipIOStreamWrapper()
{
    if (m_iostr)
    {
        m_iostr.flush();
    }
}

std::ios::seekdir SomiZipIOStreamWrapper::toSeekdir(SeekDir sd)
{
    switch (sd)
    {
        case SeekDir::beg:
            return std::ios::beg;

        case SeekDir::cur:
            return std::ios::cur;

        case SeekDir::end:
            return std::ios::end;

        default:
            return std::ios::beg;
    }
}

// deStreamingZip implementation

SomiStreamingZip::SomiStreamingZip(std::unique_ptr<SomiZipStreamWrapper> w)
: m_iostr(std::move(w) /* use r-value unique_ptr constructor*/)
, m_iobuff{}
, m_z_stream_out(malloc(sizeof(z_stream)))
, m_z_stream_in(malloc(sizeof(z_stream)))
, m_crc32(new CRC32Hash())
, m_cdr(new std::vector<_zip_dirent>())
{
}

SomiStreamingZip::SomiStreamingZip(std::iostream& iostr)
: m_iostr(std::make_unique<SomiZipIOStreamWrapper>(iostr) /* use r-value unique_ptr constructor*/)
, m_iobuff{}
, m_z_stream_out(malloc(sizeof(z_stream)))
, m_z_stream_in(malloc(sizeof(z_stream)))
, m_crc32(new CRC32Hash())
, m_cdr(new std::vector<_zip_dirent>())
{
}

SomiStreamingZip::~SomiStreamingZip()
{
    delete static_cast<CRC32Hash*>(m_crc32);
    delete static_cast<std::vector<_zip_dirent>*>(m_cdr);
    free(m_z_stream_in);
    free(m_z_stream_out);
}

bool SomiStreamingZip::addCentralDirectory()
{
    auto cd_offset = m_iostr->tellp();
    if (!m_iostr->good())
    {
        return false;
    }
    uint64_t cd_size = 0;

    const std::vector<_zip_dirent>* cdr = static_cast<const std::vector<_zip_dirent>*>(m_cdr);
    for (const auto& entry : *cdr)
    {
        std::vector<uint8_t> dirent;
        dirent.reserve(CD64ENTRYSIZE + entry.filename.length());

        _zip_put(dirent, CENTRAL_MAGIC, 4);                  // central file header signature   4 bytes  (0x02014b50)
        _zip_put_16(dirent, 63 | (ZIP_OPSYS_DEFAULT << 8));  // version made by                 2 bytes
        _zip_put_16(dirent, 45);                             // version needed to extract       2 bytes
        _zip_put_16(dirent, ZIP_GPBF_DATA_DESCRIPTOR);       // general purpose bit flag        2 bytes
        _zip_put_16(dirent, entry.comp_method);              // compression method              2 bytes
        _zip_put_16(dirent, entry.file_time);                // last mod file time              2 bytes
        _zip_put_16(dirent, entry.file_date);                // last mod file date              2 bytes
        _zip_put_32(dirent, entry.crc);                      // crc-32                          4 bytes
        _zip_put_32(dirent, UINT32_MAX);                     // compr. size (UINT32_MAX for for ZIP64)  4 bytes
        _zip_put_32(dirent, UINT32_MAX);                     // uncomp. size (UINT32_MAX for for ZIP64) 4 bytes
        _zip_put_16(dirent, static_cast<uint16_t>(entry.filename.length()));  // file name length       2 bytes
        _zip_put_16(dirent, CD64EXTRALEN);                                    // extra field length              2 bytes
        _zip_put_16(dirent, 0);                                               // file comment length             2 bytes
        _zip_put_16(dirent, 0);                                               // disk number start               2 bytes
        _zip_put_16(dirent, 0);                                               // internal file attributes        2 bytes
        _zip_put_32(dirent, ZIP_EXT_ATTRIB_DEFAULT);                          // external file attributes        4 bytes
        _zip_put_32(dirent, UINT32_MAX);                                      // relative offset of local header 4 bytes
        _zip_put(dirent, entry.filename);                                     // file name (variable size)
        //                                                  // extra field (variable size)
        _zip_put_16(dirent, 1u);                                   // ZIP64 extra data signature      2 bytes
        _zip_put_16(dirent, 24u);                                  // extra data size (added below)   2 bytes
        _zip_put_64(dirent, entry.uncomp_size);                    // original uncompressed file size 8 bytes
        _zip_put_64(dirent, entry.comp_size);                      // compressed file size            8 bytes
        _zip_put_64(dirent, static_cast<uint64_t>(entry.offset));  // relative offset of local header        8 bytes
        //                                                  // file comment (variable size)
        m_iostr->write(reinterpret_cast<const char*>(dirent.data()), dirent.size());

        if (!m_iostr->good())
        {
            return false;
        }
        cd_size += dirent.size();
    }

    auto eocd_offset = m_iostr->tellp();

    // end of central directory record for ZIP64
    std::vector<uint8_t> eocd64;
    eocd64.reserve(EOCD64LEN);

    _zip_put(eocd64, EOCD64_MAGIC, 4);                      // end of central dir signature ZIP64   4 bytes  (0x06064b50)
    _zip_put_64(eocd64, EOCD64LEN - 12);                    // size of the EOCD64 minus 12     8 bytes
    _zip_put_16(eocd64, 63 | (ZIP_OPSYS_DEFAULT << 8));     // version made by                 2 bytes
    _zip_put_16(eocd64, 45);                                // version needed to extract       2 bytes
    _zip_put_32(eocd64, 0);                                 // number of this disk             4 bytes
    _zip_put_32(eocd64, 0);                                 // disk where central directory starts                4 bytes
    _zip_put_64(eocd64, cdr->size());                       // number of central directory records on this disk   8 bytes
    _zip_put_64(eocd64, cdr->size());                       // total number of central directory records          8 bytes
    _zip_put_64(eocd64, cd_size);                           // size of the central directory   8 bytes
    _zip_put_64(eocd64, static_cast<uint64_t>(cd_offset));  // offset of start of central
    //                                                  // directory with respect to
    //                                                  // the starting disk number        8 bytes

    m_iostr->write(reinterpret_cast<const char*>(eocd64.data()), eocd64.size());
    if (!m_iostr->good())
    {
        return false;
    }

    // end of central directory ZIP64 locator
    std::vector<uint8_t> eocdloc;
    eocdloc.reserve(EOCD64LOCLEN);
    _zip_put(eocdloc, EOCD64LOC_MAGIC, 4);
    _zip_put_32(eocdloc, 0);
    _zip_put_64(eocdloc, static_cast<uint64_t>(eocd_offset));
    _zip_put_32(eocdloc, 1);

    m_iostr->write(reinterpret_cast<const char*>(eocdloc.data()), eocdloc.size());

    if (!m_iostr->good())
    {
        return false;
    }

    // end of central directory record (inherited)
    const std::string stream_comment = "ns-somi";

    std::vector<uint8_t> eocd;
    eocd.reserve(EOCDLEN + stream_comment.length());

    _zip_put(eocd, EOCD_MAGIC, 4);  // end of central dir signature    4 bytes  (0x06054b50)
    _zip_put_16(eocd, 0);           // number of this disk             2 bytes
    _zip_put_16(eocd, 0);           // number of the disk with the
    //                               // start of the central directory  2 bytes
    _zip_put_16(eocd, UINT16_MAX);  // total number of entries in the
    //                               // central directory on this disk  2 bytes
    _zip_put_16(eocd, UINT16_MAX);  // total number of entries in
    //                               // the central directory           2 bytes
    _zip_put_32(eocd, UINT32_MAX);  // size of the central directory   4 bytes
    _zip_put_32(eocd, UINT32_MAX);  // offset of start of central
    //                               // directory with respect to
    //                               // the starting disk number        4 bytes
    _zip_put_16(eocd, static_cast<uint16_t>(stream_comment.length()));  // .ZIP file comment length        2 bytes
    _zip_put(eocd, stream_comment);

    m_iostr->write(reinterpret_cast<const char*>(eocd.data()), eocd.size());
    return m_iostr->good();
}

bool SomiStreamingZip::readCentralDirectory()
{
    m_iostr->seekg(0, SomiZipStreamWrapper::SeekDir::end);
    ssize_t file_size = m_iostr->tellg();

    if (!m_iostr->good())
    {
        return false;
    }

    if (file_size == 0)
    {
        return true;
    }

    if (file_size < EOCDLEN)
    {
        return false;
    }

    std::vector<uint8_t> eocd;
    eocd.resize(EOCDLEN);

    bool eocd_found = false;
    auto min_offset = file_size > (UINT16_MAX + EOCDLEN) ? file_size - (UINT16_MAX + EOCDLEN) : 0;
    auto offset = file_size - EOCDLEN;
    for (; offset != min_offset; --offset)
    {
        m_iostr->seekg(offset, SomiZipStreamWrapper::SeekDir::beg);
        if (!m_iostr->good())
        {
            return false;
        }

        m_iostr->read(reinterpret_cast<char*>(&eocd[0]), 4);
        if (!m_iostr->good())
        {
            return false;
        }

        auto it = eocd.begin();
        if (EOCD_MAGIC_UINT == _zip_get_32(it))
        {
            // read the rest of the EOCD
            m_iostr->read(reinterpret_cast<char*>(&eocd[4]), EOCDLEN - 4);
            if (!m_iostr->good())
            {
                return false;
            }
            eocd_found = true;
            break;
        }
    }
    if (!eocd_found)
    {
        return false;
    }

    auto it = eocd.begin();
    it += 10;                            // go to "total number of entries in the central directory"
    auto num_entries = _zip_get_16(it);  // total number of entries in the central directory
    auto cd_size = _zip_get_32(it);      // size of the central directory
    auto cd_offset = _zip_get_32(it);    // offset of start of central directory with respect to
    // the starting disk number
    if (num_entries != UINT16_MAX && cd_size != UINT32_MAX && cd_offset != UINT32_MAX)  // Not ZIP64 ?
    {
        // we support only ZIP64
        return false;
    }

    offset -= EOCD64LOCLEN;
    m_iostr->seekg(offset, SomiZipStreamWrapper::SeekDir::beg);
    if (!m_iostr->good())
    {
        return false;
    }

    // ZIP64 end of central directory locator
    std::vector<uint8_t> eocd64loc;
    eocd64loc.resize(EOCD64LOCLEN);

    m_iostr->read(reinterpret_cast<char*>(&eocd64loc[0]), EOCD64LOCLEN);
    if (!m_iostr->good())
    {
        return false;
    }

    it = eocd64loc.begin();
    if (EOCD64LOC_MAGIC_UINT != _zip_get_32(it))
    {
        return false;
    }

    it += 4;                               // go to "offset of the END of central directory (EOCD64)"
    auto eocd_offset64 = _zip_get_64(it);  // offset of the END of central directory (EOCD64)

    m_iostr->seekg(static_cast<ssize_t>(eocd_offset64), SomiZipStreamWrapper::SeekDir::beg);
    if (!m_iostr->good())
    {
        return false;
    }

    // end of central directory record for ZIP64
    std::vector<uint8_t> eocd64;
    eocd64.reserve(EOCD64LEN);

    m_iostr->read(reinterpret_cast<char*>(eocd64.data()), EOCD64LEN);
    if (!m_iostr->good() || m_iostr->gcount() != EOCD64LEN)
    {
        return false;
    }

    it = eocd64.begin();
    if (EOCD64_MAGIC_UINT != _zip_get_32(it))
    {
        return false;
    }

    it += 28;                                 // go to "total number of central directory records"
    auto total_cd_records = _zip_get_64(it);  // total number of central directory records
    auto cd_size64 = _zip_get_64(it);         // size of the central directory
    auto cd_offset64 = _zip_get_64(it);       // offset of start of central directory with respect to
    // the starting disk number

    m_iostr->seekg(static_cast<ssize_t>(cd_offset64), SomiZipStreamWrapper::SeekDir::beg);
    if (!m_iostr->good())
    {
        return false;
    }

    std::vector<uint8_t> cd;
    cd.resize(cd_size64);

    m_iostr->read(reinterpret_cast<char*>(&cd[0]), cd_size64);
    if (!m_iostr->good())
    {
        return false;
    }

    it = cd.begin();
    auto cdr = static_cast<std::vector<_zip_dirent>*>(m_cdr);
    cdr->clear();
    cdr->reserve(total_cd_records);
    for (size_t i = 0; i < total_cd_records; ++i)
    {
        if (CENTRAL_MAGIC_UINT != _zip_get_32(it))
        {
            return false;
        }
        it += 4;                                          // skip "version made by" and "version needed to extract"    4 bytes
        if (ZIP_GPBF_DATA_DESCRIPTOR != _zip_get_16(it))  // general purpose bit flag       2 bytes
        {
            return false;
        }
        _zip_dirent dirent;
        dirent.comp_method = _zip_get_16(it);  // compression method              2 bytes
        dirent.file_time = _zip_get_16(it);    // last mod file time              2 bytes
        dirent.file_date = _zip_get_16(it);    // last mod file date              2 bytes
        dirent.crc = _zip_get_32(it);          // crc-32                          4 bytes

        if (UINT32_MAX != _zip_get_32(it))  // compressed size, check ZIP64 mode   4 bytes
        {
            return false;
        }

        if (UINT32_MAX != _zip_get_32(it))  // uncompressed size, check ZIP64 mode 4 bytes
        {
            return false;
        }

        auto filename_length = _zip_get_16(it);  // file name length                2 bytes

        if (CD64EXTRALEN != _zip_get_16(it))  // extra field length              2 bytes
        {
            return false;
        }

        auto file_comment_length = _zip_get_16(it);  // file comment length             2 bytes
        it += 2;                                     // disk number start               2 bytes
        it += 2;                                     // internal file attributes        2 bytes
        it += 4;                                     // external file attributes        4 bytes
        if (UINT32_MAX != _zip_get_32(it))           // relative offset of local header 4 bytes
        {
            return false;
        }
        dirent.filename.assign(it, it + filename_length);  // file name (variable size)
        it += filename_length;
        it += file_comment_length;  // file comment (variable size)
        if (1 != _zip_get_16(it))   // ZIP64 extra data signature      2 bytes
        {
            return false;
        }
        if (24 != _zip_get_16(it))  // extra data size (added below)   2 bytes
        {
            return false;
        }
        dirent.uncomp_size = _zip_get_64(it);                   // original uncompressed file size 8 bytes
        dirent.comp_size = _zip_get_64(it);                     // compressed file size            8 bytes
        dirent.offset = static_cast<int64_t>(_zip_get_64(it));  // relative offset of local header 8 bytes
        cdr->push_back(dirent);
    }

    return true;
}

bool SomiStreamingZip::markEntryUnavailable(const std::string& entry_name)
{
    auto cdr = static_cast<std::vector<_zip_dirent>*>(m_cdr);
    auto it_end = std::remove_if(cdr->begin(),
        cdr->end(),
        [&entry_name](const auto& dirent)
        {
            return dirent.filename == entry_name;
        });
    auto result = it_end != cdr->end();
    if (result)
    {
        cdr->erase(it_end, cdr->end());
    }
    return result;
}

void SomiStreamingZip::getFilenamesFromCentralDirectory(std::unordered_set<std::string>& entry_names) const
{
    const std::vector<_zip_dirent>* cdr = static_cast<const std::vector<_zip_dirent>*>(m_cdr);
    entry_names.clear();
    entry_names.reserve(cdr->size());
    for (const auto& dirent : *cdr)
    {
        entry_names.insert(dirent.filename);
    }
}

bool SomiStreamingZip::isEntryExists(const std::string& entry_name)
{
    return findEntry(entry_name) != nullptr;
}

bool SomiStreamingZip::openEntryForReading(const std::string& entry_name)
{
    m_opened_entry = findEntry(entry_name);
    if (!m_opened_entry)
    {
        return false;
    }

    // initialize decompression engine
    auto zip_in_stream = static_cast<z_stream*>(m_z_stream_in);
    memset(zip_in_stream, 0, sizeof(z_stream));
    static_cast<CRC32Hash*>(m_crc32)->Reset();

    // wbits < 0 indicates no zlib header inside the data.
    if (inflateInit2(zip_in_stream, -MAX_WBITS) != Z_OK)
    {
        inflateEnd(zip_in_stream);
        return false;
    }

    m_iostr->seekg(static_cast<_zip_dirent*>(m_opened_entry)->offset + static_cast<ssize_t>(LENTRYSIZE + entry_name.length()),
        SomiZipStreamWrapper::SeekDir::beg);
    return m_iostr->good();
}

bool SomiStreamingZip::getReadingEntryUncompressedSize(size_t& size)
{
    if (m_opened_entry == nullptr)
    {
        return false;
    }
    size = static_cast<_zip_dirent*>(m_opened_entry)->uncomp_size;
    return true;
}

void SomiStreamingZip::closeReadingEntry()
{
    auto zip_in_stream = static_cast<z_stream*>(m_z_stream_in);
    inflateEnd(zip_in_stream);
    m_opened_entry = nullptr;
}

SomiStreamingZip::ZStreamState SomiStreamingZip::readEntry(uint8_t* dst, size_t& count)
{
    if (m_opened_entry == nullptr)
    {
        return ZStreamState::IllegalState;
    }

    auto z_result = decompressBlock(dst, count);
    if (z_result == ZStreamState::DecompressError || z_result == ZStreamState::ReadError)
    {
        return z_result;
    }

    auto crc = static_cast<CRC32Hash*>(m_crc32);
    crc->Update(dst, count);
    const _zip_dirent* opened_entry = static_cast<const _zip_dirent*>(m_opened_entry);
    if (z_result == ZStreamState::EndOfStream)
    {
        if (opened_entry->crc != crc->Evaluate())
        {
            return ZStreamState::CRCError;
        }
    }
    return z_result;
}

bool SomiStreamingZip::addHeader(const std::string& entry_name)
{
    // initialize compression engine
    auto zip_out_stream = static_cast<z_stream*>(m_z_stream_out);
    memset(zip_out_stream, 0, sizeof(z_stream));
    static_cast<CRC32Hash*>(m_crc32)->Reset();
    // wbits < 0 indicates no zlib header inside the data.
    if (deflateInit2(zip_out_stream, Z_BEST_COMPRESSION, Z_DEFLATED, -MAX_WBITS, MAX_MEM_LEVEL, Z_DEFAULT_STRATEGY) != Z_OK)
    {
        deflateEnd(zip_out_stream);
        return false;
    }

    uint16_t file_time, file_date;
    _zip_u2d_time(time(0), file_time, file_date);

    if (entry_name.length() > UINT16_MAX)
        return false;

    m_iostr->seekp(0, SomiZipStreamWrapper::SeekDir::end);
    if (!m_iostr->good())
    {
        return false;
    }

#ifndef _MSC_VER
    _zip_dirent dir = { .comp_method = ZIP_CM_DEFLATE,
        .crc = 0,
        .comp_size = 0,
        .uncomp_size = 0,
        .filename = entry_name,
        .offset = m_iostr->tellp(),
        .file_time = file_time,
        .file_date = file_date };
#else
    _zip_dirent dir = { ZIP_CM_DEFLATE, 0, 0, 0, dst, m_iostr->tellp(), file_time, file_date };
#endif

    // Local file header
    std::vector<uint8_t> dirent;
    dirent.reserve(LENTRYSIZE + entry_name.length());

    _zip_put(dirent, LOCAL_MAGIC, 4);               // local file header signature      4 bytes  (0x04034b50)
    _zip_put_16(dirent, 45);                        // version needed to extract        2 bytes
    _zip_put_16(dirent, ZIP_GPBF_DATA_DESCRIPTOR);  // general purpose bit flag         2 bytes
    _zip_put_16(dirent, dir.comp_method);           // compression method               2 bytes
    _zip_put_16(dirent, dir.file_time);             // last mod file time               2 bytes
    _zip_put_16(dirent, dir.file_date);             // last mod file date               2 bytes
    // it should be zero because we're using GPBF_DATA flag, so crc and sizes will be presented later
    // and MacOS is very sensitive in checkig zip format (instead of Win)
    _zip_put_32(dirent, 0);                                           // crc-32                           4 bytes
    _zip_put_32(dirent, UINT32_MAX);                                  // compressed size ZIP64            4 bytes
    _zip_put_32(dirent, UINT32_MAX);                                  // uncompressed size ZIP64          4 bytes
    _zip_put_16(dirent, static_cast<uint16_t>(entry_name.length()));  // file name length 2 bytes
    _zip_put_16(dirent, 0);                                           // extra field length               2 bytes
    _zip_put(dirent, entry_name);                                     // file name (variable size)
    //                                              // extra field (variable size)

    // remove old entry from m_cdr if exists
    markEntryUnavailable(entry_name);

    // add new entry
    static_cast<std::vector<_zip_dirent>*>(m_cdr)->push_back(dir);
    m_iostr->write(reinterpret_cast<const char*>(dirent.data()), dirent.size());
    return m_iostr->good();
}

bool SomiStreamingZip::addBody(const uint8_t* src, size_t count)
{
    auto& zd = static_cast<std::vector<_zip_dirent>*>(m_cdr)->back();
    auto crc32hash = static_cast<CRC32Hash*>(m_crc32);
    zd.uncomp_size += count;
    crc32hash->Update(src, count);
    return compressBlock(src, count);
}

bool SomiStreamingZip::addFooter()
{
    if (!compressBlock(nullptr, 0))
    {
        return false;
    }

    auto& zd = static_cast<std::vector<_zip_dirent>*>(m_cdr)->back();

    zd.crc = static_cast<uint32_t>(static_cast<CRC32Hash*>(m_crc32)->Evaluate());

    // Data descriptor
    std::vector<uint8_t> data_descr;
    data_descr.reserve(24);
    _zip_put(data_descr, DATADES_MAGIC, 4);   // data des header signature       4 bytes  (0x08074b50)
    _zip_put_32(data_descr, zd.crc);          // crc-32                          4 bytes
    _zip_put_64(data_descr, zd.comp_size);    // compressed size ZIP64           8 bytes
    _zip_put_64(data_descr, zd.uncomp_size);  // uncompressed size ZIP64         8 bytes

    m_iostr->write(reinterpret_cast<const char*>(data_descr.data()), data_descr.size());
    return m_iostr->good();
}

bool SomiStreamingZip::compressBlock(const uint8_t* src, size_t count)
{
    auto zip_out_stream = static_cast<z_stream*>(m_z_stream_out);
    zip_out_stream->next_in = const_cast<Bytef*>(src);
    zip_out_stream->avail_in = static_cast<unsigned int>(count);
    int result = 0;
    do
    {
        zip_out_stream->next_out = m_iobuff;
        zip_out_stream->avail_out = CHUNK_SIZE;

        result = deflate(zip_out_stream, src != nullptr ? Z_NO_FLUSH : Z_FINISH);
        auto nbytes = CHUNK_SIZE - zip_out_stream->avail_out;

        if (nbytes)
        {
            m_iostr->write(reinterpret_cast<const char*>(m_iobuff), nbytes);
            if (!m_iostr->good())
            {
                deflateEnd(zip_out_stream);
                return false;
            }
            static_cast<std::vector<_zip_dirent>*>(m_cdr)->back().comp_size += nbytes;
        }
    } while (src != nullptr ? zip_out_stream->avail_out == 0 : result != Z_STREAM_END);

    if (src == nullptr)
    {
        // compression has completed
        deflateEnd(zip_out_stream);
    }
    return true;
}

SomiStreamingZip::ZStreamState SomiStreamingZip::decompressBlock(uint8_t* dst, size_t& count)
{
    auto zip_in_stream = static_cast<z_stream*>(m_z_stream_in);
    const _zip_dirent* opened_entry = static_cast<const _zip_dirent*>(m_opened_entry);

    zip_in_stream->avail_out = static_cast<uInt>(count);
    zip_in_stream->next_out = dst;

    ZStreamState result = ZStreamState::Continue;

    do
    {
        uint64_t available_compressed_size = opened_entry->comp_size - zip_in_stream->total_in;

        if (zip_in_stream->avail_in == 0 && available_compressed_size > 0)
        {
            uint64_t src_block_len = (available_compressed_size >= CHUNK_SIZE) ? CHUNK_SIZE : available_compressed_size;
            m_iostr->read(reinterpret_cast<char*>(m_iobuff), src_block_len);
            if (!m_iostr->good())
            {
                result = ZStreamState::ReadError;
                break;
            }
            zip_in_stream->avail_in = static_cast<uInt>(src_block_len);
            zip_in_stream->next_in = m_iobuff;
        }

        auto res = inflate(zip_in_stream, Z_NO_FLUSH);
        if (res == Z_STREAM_END)
        {
            result = ZStreamState::EndOfStream;
            break;
        }

        if (res != Z_OK)
        {
            result = ZStreamState::DecompressError;
            break;
        }
    } while (zip_in_stream->avail_out != 0);
    count -= zip_in_stream->avail_out;
    return result;
}

void* SomiStreamingZip::findEntry(const std::string& entry_name)
{
    auto cdr = static_cast<std::vector<_zip_dirent>*>(m_cdr);
    auto it = std::find_if(cdr->begin(),
        cdr->end(),
        [&entry_name](const auto& dirent)
        {
            return dirent.filename == entry_name;
        });
    return it != cdr->end() ? &(*it) : nullptr;
}
