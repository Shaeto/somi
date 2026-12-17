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

#ifndef NSSOMI_WEB_IOSTREAM_H
#define NSSOMI_WEB_IOSTREAM_H

#include <ostream>
#include <somi/webapi/webstream.h>

namespace somi
{

namespace web
{

/* std::ostream over web output stream
  it is useful for some dcmtk classes for example DicomImage export to PNG, BMP etc formats

  using namespace somi::web;

  std::shared_ptr<OutputStream> web_out_strm = rsp.begin_document_transfer("image/png", "image/png");
  if (doc_out_strm->begin_document("", "image/png")) {
    DcmFileFormat dfile;
    OFCondition cond = dfile.loadFile("image.dcm");
    if (cond.good()) {
      DiPNGPlugin pngPlugin;
      ....
      DcmDataset *dataset = dfile.getDataset();
      E_TransferSyntax xfer = dataset->getOriginalXfer();

      DicomImage di(&dfile, xfer);

      OStream ost(doc_out_strm);
      int result = di.writePluginFormat(&pngPlugin, ost);
    }
    doc_out_strm->end_document();
 }
 doc_out_strm->finish();
*/

class OStreamBuffer : public std::streambuf
{
private:
    OStreamBuffer(const OStreamBuffer&);
    OStreamBuffer& operator=(const OStreamBuffer&);

    static const int s_buf_size = 4092;
    static const int s_pback_size = 4;
    char buffer[s_buf_size];

    void init(std::shared_ptr<OutputStream> s)
    {
        m_web_stream = s;
        setp(buffer, buffer + s_buf_size - 1);
    }

    long int flushoutput()
    {
        const long int num = pptr() - pbase();
        const uint8_t* p = reinterpret_cast<const uint8_t*>(pbase());
        long int _num;

        while ((_num = pptr() - pbase()) > 0)
        {
            ssize_t written = m_web_stream->write(p, static_cast<size_t>(_num));
            if (written <= 0)
                return traits_type::eof();

            pbump(static_cast<int>(-written));
            p += written;
        }
        return num;
    }

public:
    OStreamBuffer(std::shared_ptr<OutputStream> s)
    {
        init(s);
    }

    void close()
    {
        OStreamBuffer::sync();
    }

    ~OStreamBuffer()
    {
        OStreamBuffer::close();
    }

protected:
    std::streamsize xsputn(const char_type* s, std::streamsize count) override
    {
        std::streamsize n = count;
        while (n > 0)
        {
            long int avail = epptr() - pptr();
            if (n <= avail)
            {
                memcpy(pptr(), s, static_cast<size_t>(n));
                pbump(static_cast<int>(n));
                n = 0;
            }
            else
            {
                memcpy(pptr(), s, static_cast<size_t>(avail));
                pbump(static_cast<int>(avail));
                n -= avail;
                s += avail;
            }

            if (epptr() == pptr())
            {
                if (flushoutput() == traits_type::eof())
                    return traits_type::eof();
            }
        }

        return count;
    }

    int_type overflow(int_type ch) override
    {
        if (ch == traits_type::eof())
        {
            if (epptr() == pptr() && flushoutput() == traits_type::eof())
                return traits_type::eof();

            return traits_type::not_eof(ch);
        }

        if (epptr() == pptr() && flushoutput() == traits_type::eof())
            return traits_type::eof();

        *(pptr()) = static_cast<char>(ch & 0xff);
        pbump(1);

        return ch;
    }

    int sync() override final
    {
        if (flushoutput() == traits_type::eof())
        {
            return -1;
        }
        return 0;
    }

private:
    std::shared_ptr<OutputStream> m_web_stream;
};

class OStream : public std::ostream
{
public:
    OStream(std::shared_ptr<OutputStream> s) : std::ios(0), std::ostream(new OStreamBuffer(s))
    {
    }
    virtual ~OStream()
    {
        delete rdbuf();
    }

protected:
private:
};

}
}
#endif