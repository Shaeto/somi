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

    int flushoutput()
    {
        const int num = pptr() - pbase();
        const uint8_t* p = reinterpret_cast<const uint8_t*> (pbase());
        int _num;

        while ((_num = pptr() - pbase()) > 0)
        {
            int written = m_web_stream->write(p, _num);
            if (written <= 0)
                return traits_type::eof();

            pbump(-written);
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
        while (n)
        {
            unsigned int avail = epptr() - pptr();
            if (n <= avail)
            {
                memcpy(pptr(), s, n);
                pbump(n);
                n = 0;
            }
            else
            {
                memcpy(pptr(), s, avail);
                pbump(avail);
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

        *(pptr()) = ch;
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