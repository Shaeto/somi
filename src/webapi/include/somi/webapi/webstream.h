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

#ifndef NSSOMI_WEB_STREAM_H
#define NSSOMI_WEB_STREAM_H

#include <memory>
#include <string>
#include <algorithm>
#include <unordered_map>

#include <somi/deque.h>  // somi::dequeue

namespace somi
{

namespace web
{

class OutputStream
{
public:
    virtual ~OutputStream(){};

    /** Returns the output position
     */
    virtual ssize_t wtellp() const = 0;

    /** write data to the output stream
     * @param s - pointer to the character string to write
     * @param count - number of characters to write
     * @return number of written characters
     */
    virtual ssize_t write(const uint8_t* s, size_t count) = 0;

    virtual ssize_t write(std::string_view s)
    {
        return write(reinterpret_cast<const uint8_t*>(s.data()), s.length());
    }

    /** finalize data transfer */
    virtual void wfinish(){};

protected:
private:
};

class InputStream
{
public:
    virtual ~InputStream(){};

    /** Returns the input position
     */
    virtual ssize_t rtellp() const = 0;

    /** read data from the input stream
     * @param s - pointer to the destination character buffer
     * @param count - maximum number of characters to read
     * @return number of read characters
     */
    virtual ssize_t read(uint8_t* s, size_t count) = 0;

protected:
private:
};

// now we use it for testing only
// this class do not free FILE handler
class FileOutputStream : public OutputStream
{
public:
    FileOutputStream(FILE* f) : m_f(f){};

    ssize_t wtellp() const override
    {
        return ftell(m_f);
    }

    using OutputStream::write;
    ssize_t write(const uint8_t* s, size_t count) override
    {
        if (!m_f)
            return -1;

        return static_cast<ssize_t>(fwrite(s, 1, count, m_f));
    }

protected:
    void wfinish() override
    {
        fflush(m_f);
    }

private:
    FILE* m_f;
};

// store data in std::string
// be careful class stores external reference!!!
class StringOutputStream : public OutputStream
{
public:
    StringOutputStream(std::string& s) : m_s(s){};

    ssize_t wtellp() const override
    {
        return static_cast<ssize_t>(m_s.length());
    }

    using OutputStream::write;
    ssize_t write(const uint8_t* s, size_t count) override
    {
        m_s.append(reinterpret_cast<const char*>(s), count);
        return static_cast<ssize_t>(count);
    }

protected:
private:
    std::string& m_s;
};

// read data from the file handler
class FileInputStream : public InputStream
{
public:
    FileInputStream(FILE* f) : m_f(f){};

    ssize_t rtellp() const override
    {
        return ftell(m_f);
    }

    ssize_t read(uint8_t* s, size_t count) override
    {
        if (!m_f)
            return -1;

        return static_cast<ssize_t>(fread(s, 1, count, m_f));
    }

protected:
private:
    FILE* m_f;
};

// fetch data from std::string
// be careful class stores external reference!!!
class StringInputStream : public InputStream
{
public:
    StringInputStream(const std::string& s) : m_pos(0), m_s(s){};

    ssize_t rtellp() const override
    {
        return static_cast<ssize_t>(m_pos);
    }

    ssize_t read(uint8_t* s, size_t count) override
    {
        if (m_pos >= m_s.length())
            return -1;

        size_t avail_bytes = std::min(count, m_s.length() - m_pos);
        std::memcpy(s, m_s.data() + m_pos, avail_bytes);
        m_pos += avail_bytes;

        return static_cast<ssize_t>(avail_bytes);
    }

protected:
private:
    size_t m_pos;
    const std::string& m_s;
};

// experimental input/output class for http libcurl based client
class DoubleEndedInputOutputStream : public InputStream, public OutputStream
{
public:
    DoubleEndedInputOutputStream();

    ssize_t rtellp() const override;
    ssize_t read(uint8_t* s, size_t count) override;

    size_t avail() const;

    ssize_t wtellp() const override;

    using OutputStream::write;
    ssize_t write(const uint8_t* s, size_t count) override;

protected:
private:
    std::unique_ptr<somi::dequeue> m_deque;
    size_t rpos, wpos;
};

class DocumentOutputStream : public OutputStream
{
    friend class DcmOutputStream;

public:
    /** start new document in the output stream
     * @param content_name - string, the document name
     * @param content_type - string, the document content type
     * @content_length - planned length of the document (optional argument!!!)
     * @return true if document was started successfully
     */
    virtual bool begin_document(std::string content_name, std::string content_type, size_t content_length = 0) = 0;

    /** finish the document
     * @return true if document was finished successfully
     */
    virtual bool end_document() = 0;

    /** finish stream
     * @return true if stream was finished successfully
     */
    virtual bool finish() = 0;

protected:
private:
};

class DocumentInputStream : public InputStream
{
    friend class DcmInputStream;

public:
    /** start read document from the input stream
     * @param content_name - string, the document name
     * @param content_type - string, the document content type
     * @return true if document was started successfully
     */
    virtual bool begin_document(std::string& content_name, std::string& content_type) = 0;

    /** finish the document reading
     * @return true if document was finished successfully
     */
    virtual bool end_document() = 0;

    /** finish stream
     * @return true if stream was finished successfully
     */
    virtual bool finish()
    {
        return true;
    };

protected:
private:
};

/*
    multipart/related document container streamer:

    rsp.status_code(200);

    std::string content_type = "application/dicom";
    std::string message_boundary = "boundary-somi-webapi";

    rsp.add_header("Content-Type", "multipart/related; type=" + content_type + "; boundary=" + message_boundary);

    MultipartRelatedDocumentOutputStream mpr_doc_strm(rsp.begin_transfer(), message_boundary);

    mpr_doc_strm.begin_document("document name 1", "content/type", <optional content_length !!!>);
    mpr_doc_strm.write(buf, len);
    ...
    mpr_doc_strm.write(buf, len);
    mpr_doc_strm.end_document();

    ...

    mpr_doc_strm.begin_document("document name N", "content/type", <optional content_length !!!>);
    mpr_doc_strm.write(buf, len);
    ...
    mpr_doc_strm.write(buf, len);
    mpr_doc_strm.end_document();

    mpr_doc_strm.finish();
*/

class MultipartRelatedDocumentOutputStream : public DocumentOutputStream
{
public:
    MultipartRelatedDocumentOutputStream(std::shared_ptr<OutputStream> stream, std::string boundary);

    ~MultipartRelatedDocumentOutputStream() override{};

    bool begin_document(std::string content_id, std::string content_type, size_t content_length = 0) override;
    bool end_document() override;
    bool finish() override;

    ssize_t wtellp() const override
    {
        return static_cast<ssize_t>(m_pos);
    }

    using OutputStream::write;
    ssize_t write(const uint8_t* s, size_t count) override;

protected:
private:
    std::shared_ptr<OutputStream> m_wos;
    std::string m_message_boundary;
    size_t m_pos;
};

class MultipartRelatedDocumentInputStream : public DocumentInputStream
{
public:
    MultipartRelatedDocumentInputStream(std::shared_ptr<InputStream> stream, std::string boundary);
    ~MultipartRelatedDocumentInputStream() override{};

    bool begin_document(std::string& content_name, std::string& content_type) override;
    bool end_document() override;

    // returns position in the current document
    ssize_t rtellp() const override;
    // reads binary data of the current document
    ssize_t read(uint8_t* s, size_t count) override;

private:
    bool read_line(std::string& s);

    size_t m_stream_pos;
    std::shared_ptr<InputStream> m_wis;
    std::string m_boundary, m_message_begin_boundary, m_message_end_boundary;
    bool m_document_started;
    size_t m_document_stream_pos;
    ssize_t m_document_length;
    std::unique_ptr<somi::dequeue> m_deque;
};

class ZipDocumentOutputStream : public DocumentOutputStream
{
public:
    ZipDocumentOutputStream(std::shared_ptr<OutputStream> stream) : m_wos(stream)
    {
    }

    ZipDocumentOutputStream(const ZipDocumentOutputStream&) = delete;
    ZipDocumentOutputStream& operator=(const ZipDocumentOutputStream&) = delete;

    virtual ~ZipDocumentOutputStream() override;

    bool begin_document(std::string content_id, std::string content_type, size_t content_length = 0) override;
    bool end_document() override;
    bool finish() override;

    ssize_t wtellp() const override
    {
        return m_wos ? m_wos->wtellp() : 0;
    }

    using OutputStream::write;
    ssize_t write(const uint8_t* s, size_t count) override;

private:
    std::shared_ptr<OutputStream> m_wos;

    void* m_z_strm = nullptr;
    void* m_crc32 = nullptr;
    void* m_cdr = nullptr;
};

// by default this container is a json array of objects (documents)
// so, begin_document / end_document just add { document }, ... into array [ ]
class JsonDocumentOutputStream : public DocumentOutputStream
{
public:
    JsonDocumentOutputStream(std::shared_ptr<OutputStream> stream);

    bool begin_document(std::string content_id, std::string content_type, size_t content_length = 0) override;
    bool end_document() override;
    bool finish() override;

    ssize_t wtellp() const override
    {
        return m_wos ? m_wos->wtellp() : 0;
    }

    using OutputStream::write;
    ssize_t write(const uint8_t* s, size_t count) override;

protected:
private:
    std::shared_ptr<OutputStream> m_wos;

    unsigned int m_doc_count;
};

class SimpleDocumentOutputStream : public DocumentOutputStream
{
public:
    SimpleDocumentOutputStream(std::shared_ptr<OutputStream> stream);

    bool begin_document(std::string content_id, std::string content_type, size_t content_length = 0) override;
    bool end_document() override;
    bool finish() override;

    ssize_t wtellp() const override
    {
        return m_wos ? m_wos->wtellp() : 0;
    }

    using OutputStream::write;
    ssize_t write(const uint8_t* s, size_t count) override;

protected:
private:
    std::shared_ptr<OutputStream> m_wos;

    unsigned int m_doc_count;
};

class SimpleDocumentInputStream : public DocumentInputStream
{
public:
    SimpleDocumentInputStream(
        std::shared_ptr<InputStream> stream, std::string content_name, std::string content_type, ssize_t content_length = -1);

    bool begin_document(std::string& content_name, std::string& content_type) override;
    bool end_document() override;

    // returns position in the current document
    ssize_t rtellp() const override
    {
        return m_wis ? m_wis->rtellp() : 0;
    }
    // reads binary data of the current document
    ssize_t read(uint8_t* s, size_t count) override;

protected:
private:
    std::shared_ptr<InputStream> m_wis;
    std::string m_content_name;
    std::string m_content_type;
    ssize_t m_content_length;
    bool m_document_started;
};

}
}
#endif