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

#include <string.h>
#include <somi/crypto/crchash.h>
#include <somi/deque.h>
#include <somi/webapi/webstream.h>
#include <somi/webapi/webutils.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/types.h>
#include <time.h>
#include <zconf.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cctype>
#include <exception>
#include <iterator>
#include <memory>
#include <utility>

#ifdef _MSC_VER
#include <time.h>
#endif

namespace somi
{

namespace web
{

MultipartRelatedDocumentOutputStream::MultipartRelatedDocumentOutputStream(
    std::shared_ptr<OutputStream> stream, std::string boundary)
: m_wos(stream)
, m_message_boundary(boundary)
{
    if (m_message_boundary.length() == 0)
        m_message_boundary = "boundary-somi-mpr";
    m_pos = 0;
}

bool MultipartRelatedDocumentOutputStream::begin_document(
    std::string content_id, std::string content_type, size_t content_length)
{
    std::string tmp_str;

    if (m_pos)
        tmp_str += "\r\n";

    tmp_str += "--" + m_message_boundary + "\r\n";

    if (content_type.length())
        tmp_str += "Content-Type: " + content_type + "\r\n";

    if (content_id.length())
        tmp_str += "Content-ID: " + somi::web::url_encode(content_id) + "\r\n";

    if (content_length)
        tmp_str += "Content-Length: " + std::to_string(content_length) + "\r\n";

    tmp_str += "\r\n";

    ssize_t r = m_wos->write(reinterpret_cast<const uint8_t*>(tmp_str.c_str()), tmp_str.length());

    return r >= 0 && static_cast<size_t>(r) >= tmp_str.length();
}

ssize_t MultipartRelatedDocumentOutputStream::write(const uint8_t* s, size_t count)
{
    ssize_t r = m_wos->write(s, count);

    if (r > 0)
        m_pos += static_cast<size_t>(r);

    return r;
}

bool MultipartRelatedDocumentOutputStream::end_document()
{
    return true;
}

bool MultipartRelatedDocumentOutputStream::finish()
{
    std::string tmp_str;

    if (m_pos)
        tmp_str += "\r\n";

    tmp_str += "--" + m_message_boundary + "--" + "\r\n";

    ssize_t r = m_wos->write(reinterpret_cast<const uint8_t*>(tmp_str.c_str()), tmp_str.length());

    m_wos->wfinish();

    return r >= 0 && static_cast<size_t>(r) >= tmp_str.length();
}

MultipartRelatedDocumentInputStream::MultipartRelatedDocumentInputStream(
    std::shared_ptr<InputStream> stream, std::string boundary)
: m_wis(stream)
, m_boundary(boundary)
, m_deque(std::make_unique<somi::dequeue>())
{
    m_stream_pos = 0;
    m_message_begin_boundary = "--" + m_boundary;
    m_message_end_boundary = "\r\n" + m_message_begin_boundary;
    m_document_started = false;
    m_document_stream_pos = 0;
    m_document_length = -1;
}

bool MultipartRelatedDocumentInputStream::begin_document(std::string& content_name, std::string& content_type)
{
    std::string line;
    std::unordered_map<std::string, std::string> header;
    std::string last_header_name, last_header_value;

    if (m_document_started)
        return false;

    std::string final_delimiter = m_message_begin_boundary + "--";

    // skip multipart/* preamble until the document start tag
    while (read_line(line))
    {
        if (line == final_delimiter)
            // finish guys
            return false;

        if (line == m_message_begin_boundary)
        {
            m_document_started = true;
            break;
        }
    }
    if (!m_document_started)
        return false;

    // parse the document headers
    // search for the document start position
    while (read_line(line))
    {
        if (line.length() == 0)
        {
            // we have found beginning of the document body
            if (last_header_name.length())
            {
                header[last_header_name] = last_header_value;
            }
            auto ih = header.find("content-id");
            if (ih != header.end())
            {
                content_name = ih->second;
            }
            else
                content_name = "";
            ih = header.find("content-type");
            if (ih != header.end())
            {
                content_type = ih->second;
            }
            else
                content_type = "";
            ih = header.find("content-length");
            if (ih != header.end())
            {
                try
                {
                    m_document_length = std::stoll(ih->second);
                }
                catch (const std::exception&)
                {
                    m_document_length = -1;
                }
            }
            else
                m_document_length = -1;
            m_document_stream_pos = m_stream_pos;
            return true;
        }

        // parse header
        bool has_name = false;
        std::string name, value;

        somi::web::trim(line);

        auto hdr_delim = std::find_if(line.begin(),
            line.end(),
            [](unsigned char ch)
            {
                return !(std::isalnum(ch) || ch == '-' || ch == '_');
            });

        if (hdr_delim != line.end())
        {
            hdr_delim = std::find_if(hdr_delim,
                line.end(),
                [](unsigned char ch)
                {
                    return !(ch == ' ');
                });

            if (hdr_delim != line.end() && *hdr_delim == ':')
            {
                name.assign(line.begin(), hdr_delim++);
                value.assign(hdr_delim, line.end());

                somi::web::rtrim(name);
                somi::web::ltrim(value);

                if (name.length())
                {
                    if (last_header_name.length())
                    {
                        header[last_header_name] = last_header_value;
                    }

                    last_header_name = name;
                    std::transform(last_header_name.begin(),
                        last_header_name.end(),
                        last_header_name.begin(),
                        [](unsigned char c)
                        {
                            return std::tolower(c);
                        });
                    last_header_value = value;
                    has_name = true;
                }
            }
        }

        if (!has_name)
        {
            // new header name was not found
            // attach line to the current header if available
            if (last_header_name.length())
            {
                if (last_header_value.length() && last_header_value.back() != ';')
                    last_header_value += ';';
                last_header_value += value;
            }
        }
    }

    m_document_started = false;

    return false;
}

bool MultipartRelatedDocumentInputStream::end_document()
{
    if (m_document_started)
    {
        // document still is opened
        // shift stream to the ending position

        uint8_t buf[4096];
        while (read(buf, sizeof(buf)) > 0)
            ;

        m_document_started = false;
        m_document_stream_pos = 0;
        m_document_length = -1;
    }

    return true;
}

ssize_t MultipartRelatedDocumentInputStream::rtellp() const
{
    if (!m_document_started)
        return 0;

    return static_cast<ssize_t>(m_document_stream_pos);
}

ssize_t MultipartRelatedDocumentInputStream::read(uint8_t* s, size_t count)
{
    if (!m_document_started)
        return -1;

    if (m_document_length >= 0)
    {
        // easy way:
        // content-length was available
        // just count number of bytes
        if (m_document_length == 0)
        {
            m_document_started = false;
            m_document_stream_pos = 0;
            m_document_length = -1;
            return 0;
        }
        size_t want_bytes = std::min(count, static_cast<size_t>(m_document_length));
        if (want_bytes > m_deque->size())
        {
            ssize_t r;
            uint8_t buf[4096];

            while (want_bytes > m_deque->size() && (r = m_wis->read(buf, 4096)) > 0)
            {
                m_deque->push_back(buf, static_cast<size_t>(r));
            }
        }
        ssize_t r = static_cast<ssize_t>(m_deque->pop_front(s, want_bytes));
        if (r > 0)
        {
            m_stream_pos += static_cast<size_t>(r);
            m_document_length -= r;
        }
        return r;
    }

    // if possible we need count + boundary length bytes in our queue
    ssize_t r;
    uint8_t buf[4096];
    size_t want_bytes = count + m_message_end_boundary.length();

    while (want_bytes > m_deque->size() && (r = m_wis->read(buf, 4096)) > 0)
    {
        m_deque->push_back(buf, static_cast<size_t>(r));
    }

    ssize_t bp = m_deque->find(m_message_end_boundary);
    if (bp > 0)
    {
        size_t avail_bytes = std::min(count, static_cast<size_t>(bp));
        r = static_cast<ssize_t>(m_deque->pop_front(s, avail_bytes));
        if (r < 0)
            return r;
        m_document_length = bp - r;
        m_stream_pos += static_cast<size_t>(r);
        return r;
    }
    size_t avail_bytes = std::min(count, m_deque->size());
    r = static_cast<ssize_t>(m_deque->pop_front(s, avail_bytes));
    if (r > 0)
    {
        m_stream_pos += static_cast<size_t>(r);
    }
    return r;
}

bool MultipartRelatedDocumentInputStream::read_line(std::string& s)
{
    uint8_t buf[4096];

    while (!m_deque->read_line(s))
    {
        ssize_t r = m_wis->read(buf, sizeof(buf));
        if (r <= 0)
            return false;
        m_deque->push_back(buf, static_cast<size_t>(r));
    }

    m_stream_pos += s.length();

    s.erase(std::find_if(s.rbegin(),
                s.rend(),
                [](unsigned char ch)
                {
                    return !(ch == '\r' || ch == '\n');
                })
                .base(),
        s.end());

    return true;
}

/*=================================*/

JsonDocumentOutputStream::JsonDocumentOutputStream(std::shared_ptr<OutputStream> stream) : m_wos(stream)
{
    m_doc_count = 0;
    m_wos->write(reinterpret_cast<const uint8_t*>("["), 1);
}

bool JsonDocumentOutputStream::begin_document(
    [[maybe_unused]] std::string content_id, [[maybe_unused]] std::string content_type, [[maybe_unused]] size_t content_length)
{
    if (m_doc_count)
        m_wos->write(reinterpret_cast<const uint8_t*>(","), 1);
    return true;
}

ssize_t JsonDocumentOutputStream::write(const uint8_t* s, size_t count)
{
    ssize_t r = m_wos->write(s, count);

    return r;
}

bool JsonDocumentOutputStream::end_document()
{
    m_doc_count++;
    return true;
}

bool JsonDocumentOutputStream::finish()
{
    m_wos->write(reinterpret_cast<const uint8_t*>("]"), 1);
    m_wos->wfinish();

    return true;
}

/*=================================*/

SimpleDocumentOutputStream::SimpleDocumentOutputStream(std::shared_ptr<OutputStream> stream) : m_wos(stream)
{
    m_doc_count = 0;
}

bool SimpleDocumentOutputStream::begin_document(
    [[maybe_unused]] std::string content_id, [[maybe_unused]] std::string content_type, [[maybe_unused]] size_t content_length)
{
    // only a single document can be streamed
    return m_doc_count == 0;
}

ssize_t SimpleDocumentOutputStream::write(const uint8_t* s, size_t count)
{
    ssize_t r = m_wos->write(s, count);

    return r;
}

bool SimpleDocumentOutputStream::end_document()
{
    m_doc_count++;
    return true;
}

bool SimpleDocumentOutputStream::finish()
{
    m_wos->wfinish();

    return true;
}

SimpleDocumentInputStream::SimpleDocumentInputStream(
    std::shared_ptr<InputStream> stream, std::string content_name, std::string content_type, ssize_t content_length)
: m_wis(stream)
, m_content_name(content_name)
, m_content_type(content_type)
, m_content_length(content_length)
{
    m_document_started = false;
}

bool SimpleDocumentInputStream::begin_document(std::string& content_name, std::string& content_type)
{
    if (m_document_started)
        return false;

    content_name = m_content_name;
    content_type = m_content_type;
    m_document_started = true;

    return true;
}

ssize_t SimpleDocumentInputStream::read(uint8_t* s, size_t count)
{
    if (!m_document_started)
        return -1;

    if (m_content_length == 0)
        return 0;

    size_t want_bytes = count;

    if (m_content_length > 0)
    {
        want_bytes = std::min(static_cast<size_t>(m_content_length), count);
    }

    ssize_t r = m_wis->read(s, want_bytes);

    if (r > 0 && m_content_length > 0)
    {
        m_content_length -= r;
    }
    return r;
}

bool SimpleDocumentInputStream::end_document()
{
    if (!m_document_started)
        return false;

    return true;
}

// experimental class for http libcurl based client

DoubleEndedInputOutputStream::DoubleEndedInputOutputStream() : m_deque(std::make_unique<somi::dequeue>())
{
    rpos = wpos = 0;
}

ssize_t DoubleEndedInputOutputStream::rtellp() const
{
    return static_cast<ssize_t>(rpos);
}

ssize_t DoubleEndedInputOutputStream::read(uint8_t* s, size_t count)
{
    size_t r = m_deque->pop_front(s, count);
    rpos += r;
    return static_cast<ssize_t>(r);
}

size_t DoubleEndedInputOutputStream::avail() const
{
    return m_deque->size();
}

ssize_t DoubleEndedInputOutputStream::wtellp() const
{
    return static_cast<ssize_t>(wpos);
}

ssize_t DoubleEndedInputOutputStream::write(const uint8_t* s, size_t count)
{
    m_deque->push_back(s, count);
    wpos += count;
    return static_cast<ssize_t>(count);
}

// ZIP CONTAINER STREAMER

// https://pkware.cachefly.net/webdocs/casestudies/APPNOTE.TXT

#define CENTRAL_MAGIC "PK\1\2"
#define LOCAL_MAGIC "PK\3\4"
#define EOCD_MAGIC "PK\5\6"
#define DATADES_MAGIC "PK\7\10"
#define EOCD64LOC_MAGIC "PK\6\7"
#define EOCD64_MAGIC "PK\6\6"
#define CDENTRYSIZE 46u
#define LENTRYSIZE 30
#define MAXCOMLEN 65536
#define MAXEXTLEN 65536
#define EOCDLEN 22
#define EOCD64LOCLEN 20
#define EOCD64LEN 56
#define CDBUFSIZE (MAXCOMLEN + EOCDLEN + EOCD64LOCLEN)
#define BUFSIZE 8192
#define EFZIP64SIZE 28
#define EF_WINZIP_AES_SIZE 7
#define MAX_DATA_DESCRIPTOR_LENGTH 24

#define ZIP_OPSYS_UNIX 0x03u
#define ZIP_OPSYS_DEFAULT ZIP_OPSYS_UNIX

#define ZIP_CM_DEFAULT -1 /* better of deflate or store */
#define ZIP_CM_DEFLATE 8  /* deflated */

#define ZIP_EM_NONE 0 /* not encrypted */

/* according to unzip-6.0's zipinfo.c, this corresponds to a regular file with rw permissions for everyone */
// #define ZIP_EXT_ATTRIB_DEFAULT (0100666u << 16)
#define ZIP_EXT_ATTRIB_DEFAULT (0640u << 16)
/* according to unzip-6.0's zipinfo.c, this corresponds to a directory with rwx permissions for everyone */
// #define ZIP_EXT_ATTRIB_DEFAULT_DIR (0040777u << 16)
#define ZIP_EXT_ATTRIB_DEFAULT_DIR (0755u << 16)

/* directory entry: general purpose bit flags */

#define ZIP_GPBF_ENCRYPTED 0x0001u         /* is encrypted */
#define ZIP_GPBF_DATA_DESCRIPTOR 0x0008u   /* crc/size after file data */
#define ZIP_GPBF_STRONG_ENCRYPTION 0x0040u /* uses strong encryption */
#define ZIP_GPBF_ENCODING_UTF_8 0x0800u    /* file name encoding is UTF-8 */

static void _zip_put(std::vector<uint8_t>& v, const std::string& s)
{
    std::transform(s.cbegin(),
        s.cend(),
        std::back_inserter(v),
        [](const char c)
        {
            return static_cast<uint8_t>(c);
        });
}

static void _zip_put(std::vector<uint8_t>& v, const char* s, size_t len)
{
    for (size_t i = 0; i < len; i++)
    {
        v.push_back(static_cast<uint8_t>(s[i]));
    }
}

[[maybe_unused]] static void _zip_put_8(std::vector<uint8_t>& v, uint8_t i)
{
    v.push_back(i);
}

static void _zip_put_16(std::vector<uint8_t>& v, uint16_t i)
{
    v.push_back(static_cast<uint8_t>(i & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 8) & 0xff));
}

static void _zip_put_32(std::vector<uint8_t>& v, uint32_t i)
{
    v.push_back(static_cast<uint8_t>(i & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 8) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 16) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 24) & 0xff));
}

[[maybe_unused]] static void _zip_put_64(std::vector<uint8_t>& v, uint64_t i)
{
    v.push_back(static_cast<uint8_t>(i & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 8) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 16) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 24) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 32) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 40) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 48) & 0xff));
    v.push_back(static_cast<uint8_t>((i >> 56) & 0xff));
}

static void _zip_u2d_time(time_t intime, uint16_t& dtime, uint16_t& ddate)
{
    struct tm* tpm;

    struct tm tm;
#ifdef _MSC_VER
    localtime_s(&tm, &intime);
    tpm = &tm;
#else
    tpm = localtime_r(&intime, &tm);
#endif

    if (tpm == NULL)
    {
        /* if localtime() fails, return an arbitrary date (1980-01-01 00:00:00) */
        ddate = (1 << 5) + 1;
        dtime = 0;
        return;
    }
    if (tpm->tm_year < 80)
    {
        tpm->tm_year = 80;
    }

    ddate = static_cast<uint16_t>(((tpm->tm_year + 1900 - 1980) << 9) + ((tpm->tm_mon + 1) << 5) + tpm->tm_mday);
    dtime = static_cast<uint16_t>(((tpm->tm_hour) << 11) + ((tpm->tm_min) << 5) + ((tpm->tm_sec) >> 1));

    return;
}

struct _zip_dirent
{
    uint16_t comp_method;
    uint32_t crc;
    uint64_t comp_size;
    uint64_t uncomp_size;
    std::string filename;
    size_t offset;
    uint16_t file_time;
    uint16_t file_date;
};

#include "zlib.h"

bool ZipDocumentOutputStream::begin_document(
    std::string content_id, std::string content_type, [[maybe_unused]] size_t content_length)
{
    // initialize compression engine
    if (!m_z_strm)
    {
        if (!(m_z_strm = malloc(sizeof(z_stream))))
            return false;
    }
    memset(m_z_strm, 0, sizeof(z_stream));
    if (!m_crc32)
    {
        m_crc32 = new CRC32Hash();
    }
    static_cast<CRC32Hash*>(m_crc32)->Reset();

    if (!m_cdr)
    {
        m_cdr = new std::vector<_zip_dirent>();
    }

    if (deflateInit2(
            static_cast<z_stream*>(m_z_strm), Z_BEST_COMPRESSION, Z_DEFLATED, -MAX_WBITS, MAX_MEM_LEVEL, Z_DEFAULT_STRATEGY)
        != Z_OK)
        return false;

    uint16_t file_time, file_date;
    _zip_u2d_time(time(0), file_time, file_date);

    std::string _filename;
    if (content_type.substr(0, 17) == "application/dicom")
    {
        _filename = content_id + ".dcm";
    }
    else
    {
        _filename = content_id;
    }

    if (_filename.length() > UINT16_MAX)
        return false;

    ssize_t wtellp = m_wos->wtellp();
    if (wtellp < 0)
        return false;

#ifndef _MSC_VER
    _zip_dirent dir = { .comp_method = ZIP_CM_DEFLATE,
        .crc = 0,
        .comp_size = 0,
        .uncomp_size = 0,
        .filename = _filename,
        .offset = static_cast<size_t>(wtellp),
        .file_time = file_time,
        .file_date = file_date };
#else
    _zip_dirent dir = { ZIP_CM_DEFLATE, 0, 0, 0, _filename, static_cast<size_t>(wtellp), file_time, file_date };
#endif

    // Local file header
    std::vector<uint8_t> dirent;
    dirent.reserve(LENTRYSIZE + _filename.length());

    _zip_put(dirent, LOCAL_MAGIC, 4);               // local file header signature      4 bytes  (0x04034b50)
    _zip_put_16(dirent, 10);                        // version needed to extract        2 bytes
    _zip_put_16(dirent, ZIP_GPBF_DATA_DESCRIPTOR);  // general purpose bit flag         2 bytes
    _zip_put_16(dirent, dir.comp_method);           // compression method               2 bytes
    _zip_put_16(dirent, dir.file_time);             // last mod file time               2 bytes
    _zip_put_16(dirent, dir.file_date);             // last mod file date               2 bytes
    // it should be zero because we're using GPBF_DATA flag, so crc and sizes will be presented later
    // and MacOS is wery sensitive in checkig zip format (instead of Win)
    _zip_put_32(dirent, 0);                                          // crc-32                           4 bytes
    _zip_put_32(dirent, 0);                                          // compressed size                  4 bytes
    _zip_put_32(dirent, 0);                                          // uncompressed size                4 bytes
    _zip_put_16(dirent, static_cast<uint16_t>(_filename.length()));  // file name length 2 bytes
    _zip_put_16(dirent, 0);                                          // extra field length               2 bytes

    _zip_put(dirent, _filename);  // file name (variable size)
    //                                              // extra field (variable size)

    static_cast<std::vector<_zip_dirent>*>(m_cdr)->push_back(dir);

    ssize_t r = m_wos->write(dirent.data(), dirent.size());

    return r > 0 && static_cast<size_t>(r) == dirent.size();
}

#define CHUNK_SIZE 65536

ssize_t ZipDocumentOutputStream::write(const uint8_t* s, size_t count)
{
    uint8_t outbuff[CHUNK_SIZE];

    static_cast<std::vector<_zip_dirent>*>(m_cdr)->back().uncomp_size += count;

    if (m_crc32)
    {
        static_cast<CRC32Hash*>(m_crc32)->Update(s, count);
    }

    z_stream* stream = static_cast<z_stream*>(m_z_strm);

    stream->next_in = const_cast<Bytef*>(s);
    stream->avail_in = static_cast<unsigned int>(count);

    do
    {
        stream->avail_out = CHUNK_SIZE;
        stream->next_out = outbuff;

        // no need to check return value
        deflate(stream, Z_NO_FLUSH);

        uint32_t nbytes = CHUNK_SIZE - stream->avail_out;

        if (nbytes)
        {
            // cppcheck-suppress uninitvar
            ssize_t r = m_wos->write(outbuff, nbytes);

            if (r != nbytes)
            {
                deflateEnd(stream);
                return -1;
            }
            static_cast<std::vector<_zip_dirent>*>(m_cdr)->back().comp_size += nbytes;
        }
    } while (stream->avail_out == 0);

    return static_cast<ssize_t>(count);
}

bool ZipDocumentOutputStream::end_document()
{
    if (!m_cdr)
        return false;

    _zip_dirent& zd = static_cast<std::vector<_zip_dirent>*>(m_cdr)->back();

    if (m_z_strm)
    {
        uint8_t outbuff[CHUNK_SIZE];

        z_stream* stream = static_cast<z_stream*>(m_z_strm);
        int result = 0;

        do
        {
            stream->next_in = NULL;
            stream->avail_in = 0;
            stream->avail_out = CHUNK_SIZE;
            stream->next_out = outbuff;

            result = deflate(stream, Z_FINISH);
            uint32_t nbytes = CHUNK_SIZE - stream->avail_out;
            if (nbytes)
            {
                // cppcheck-suppress uninitvar
                ssize_t r = m_wos->write(outbuff, nbytes);
                if (r != nbytes)
                {
                    deflateEnd(stream);
                    return false;
                }
                zd.comp_size += nbytes;
            }
        } while (result != Z_STREAM_END);
        deflateEnd(stream);
    }

    // Data descriptor
    std::vector<uint8_t> data_descr;

    zd.crc = 0;

    if (zd.comp_size > UINT32_MAX || zd.uncomp_size > UINT32_MAX)
    {
        // TODO: validate sizes and decide use or not ZIP64
        return false;
    }

    uint32_t doc_compressed_size = static_cast<uint32_t>(zd.comp_size);
    uint32_t doc_uncompressed_size = static_cast<uint32_t>(zd.uncomp_size);

    if (m_crc32)
    {
        zd.crc = static_cast<CRC32Hash*>(m_crc32)->Evaluate();
    }

    _zip_put(data_descr, DATADES_MAGIC, 4);          // data des header signature       4 bytes  (0x08074b50)
    _zip_put_32(data_descr, zd.crc);                 // crc-32                          4 bytes
    _zip_put_32(data_descr, doc_compressed_size);    // compressed size                 4 bytes
    _zip_put_32(data_descr, doc_uncompressed_size);  // uncompressed size               4 bytes

    ssize_t r = m_wos->write(data_descr.data(), data_descr.size());

    return r > 0 && static_cast<size_t>(r) == data_descr.size();
}

bool ZipDocumentOutputStream::finish()
{
    // central directory headers
    // todo: use Zip64 structure ?

    uint32_t cd_offset = static_cast<uint32_t>(m_wos->wtellp());
    uint32_t cd_size = 0;

    auto ents = static_cast<std::vector<_zip_dirent>*>(m_cdr);
    for (const auto& n : *ents)
    {
        std::vector<uint8_t> dirent;

        if (n.comp_size > UINT32_MAX || n.uncomp_size > UINT32_MAX || n.filename.length() > UINT16_MAX)
        {
            // TODO: validate sizes and decide use or not ZIP64
            return false;
        }

        dirent.reserve(CDENTRYSIZE + n.filename.length());

        _zip_put(dirent, CENTRAL_MAGIC, 4);                         // central file header signature   4 bytes  (0x02014b50)
        _zip_put_16(dirent, 63 | (ZIP_OPSYS_DEFAULT << 8));         // version made by                 2 bytes
        _zip_put_16(dirent, 10);                                    // version needed to extract       2 bytes
        _zip_put_16(dirent, ZIP_GPBF_DATA_DESCRIPTOR);              // general purpose bit flag        2 bytes
        _zip_put_16(dirent, n.comp_method);                         // compression method              2 bytes
        _zip_put_16(dirent, n.file_time);                           // last mod file time              2 bytes
        _zip_put_16(dirent, n.file_date);                           // last mod file date              2 bytes
        _zip_put_32(dirent, n.crc);                                 // crc-32                          4 bytes
        _zip_put_32(dirent, static_cast<uint32_t>(n.comp_size));    // compressed size    4 bytes
        _zip_put_32(dirent, static_cast<uint32_t>(n.uncomp_size));  // uncompressed size  4 bytes
        _zip_put_16(dirent, static_cast<uint16_t>(n.filename.length()));  // file name length   2 bytes
        _zip_put_16(dirent, 0);                                           // extra field length              2 bytes
        _zip_put_16(dirent, 0);                                           // file comment length             2 bytes
        _zip_put_16(dirent, 0);                                           // disk number start               2 bytes
        _zip_put_16(dirent, 0);                                           // internal file attributes        2 bytes
        _zip_put_32(dirent, ZIP_EXT_ATTRIB_DEFAULT);                      // external file attributes        4 bytes
        _zip_put_32(dirent, static_cast<uint32_t>(n.offset));             // relative offset of local header 4 bytes
        _zip_put(dirent, n.filename);                                     // file name (variable size)
        //                                                  // extra field (variable size)
        //                                                  // file comment (variable size)

        ssize_t r = m_wos->write(dirent.data(), dirent.size());

        if (r < 0 || static_cast<size_t>(r) != dirent.size())
            return false;

        cd_size += static_cast<uint32_t>(r);
    }

    // end of central directory record
    std::string stream_comment = "ns-somi webapi";
    std::vector<uint8_t> eocd;

    if (stream_comment.length() > UINT16_MAX || ents->size() > UINT16_MAX)
        return false;

    eocd.reserve(EOCDLEN + stream_comment.length());

    _zip_put(eocd, EOCD_MAGIC, 4);  // end of central dir signature    4 bytes  (0x06054b50)
    _zip_put_16(eocd, 0);           // number of this disk             2 bytes
    _zip_put_16(eocd, 0);           // number of the disk with the
    //                                                    // start of the central directory  2 bytes
    _zip_put_16(eocd, static_cast<uint16_t>(ents->size()));  // total number of entries in the
    //                                                    // central directory on this disk  2 bytes
    _zip_put_16(eocd, static_cast<uint16_t>(ents->size()));  // total number of entries in
    //                                                    // the central directory           2 bytes
    _zip_put_32(eocd, cd_size);    // size of the central directory   4 bytes
    _zip_put_32(eocd, cd_offset);  // offset of start of central
    //                                                    // directory with respect to
    //                                                    // the starting disk number        4 bytes
    _zip_put_16(eocd, static_cast<uint16_t>(stream_comment.length()));  // .ZIP file comment length        2 bytes
    _zip_put(eocd, stream_comment);                                     // .ZIP file comment       (variable size)

    ssize_t r = m_wos->write(eocd.data(), eocd.size());

    if (r < 0 || static_cast<size_t>(r) != eocd.size())
        return false;

    ents->clear();

    m_wos->wfinish();

    return true;
}

ZipDocumentOutputStream::~ZipDocumentOutputStream()
{
    if (m_z_strm)
    {
        free(m_z_strm);
    }
    if (m_crc32)
    {
        delete static_cast<CRC32Hash*>(m_crc32);
    }
    if (m_cdr)
    {
        delete static_cast<std::vector<_zip_dirent>*>(m_cdr);
    }
}

}
}