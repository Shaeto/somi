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

#include <somi/dicom/callback_stream.h>
#include <string.h>

/// @brief Stream buffer with callback. Internal class.
class SomiStreamBufWithCallback : public std::streambuf
{
    friend class StreamWithCallback;

public:
    SomiStreamBufWithCallback(const SomiStreamBufWithCallback&) = delete;
    SomiStreamBufWithCallback& operator=(const SomiStreamBufWithCallback&) = delete;
    SomiStreamBufWithCallback(SomiStreamCallback* callback);
    ~SomiStreamBufWithCallback();
    void close();

protected:
    std::streamsize xsputn(const char_type* s, std::streamsize count) override;
    int_type overflow(int_type ch) override;
    int sync() override;

private:
    static const int s_buf_size = 4092;
    static const int s_pback_size = 4;
    char buffer[s_buf_size + s_pback_size];
    SomiStreamCallback* m_callback;

    ssize_t flushoutput();
};

SomiStreamBufWithCallback::SomiStreamBufWithCallback(SomiStreamCallback* callback) : m_callback(callback)
{
    setp(buffer, buffer + s_buf_size - 1);
};

SomiStreamBufWithCallback::~SomiStreamBufWithCallback()
{
    SomiStreamBufWithCallback::close();
}

void SomiStreamBufWithCallback::close()
{
    SomiStreamBufWithCallback::sync();
}

SomiStreamBufWithCallback::int_type SomiStreamBufWithCallback::overflow(int_type ch)
{
    if (ch == traits_type::eof())
    {
        if (epptr() == pptr() && flushoutput() == traits_type::eof())
            return traits_type::eof();

        return traits_type::not_eof(ch);
    }

    if (epptr() == pptr() && flushoutput() == traits_type::eof())
        return traits_type::eof();

    *(pptr()) = static_cast<char>(ch);
    pbump(1);

    return ch;
}

std::streamsize SomiStreamBufWithCallback::xsputn(const char_type* s, std::streamsize count)
{
    std::streamsize n = count;
    while (n)
    {
        ssize_t avail = epptr() - pptr();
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

int SomiStreamBufWithCallback::sync()
{
    if (flushoutput() == traits_type::eof())
    {
        return -1;  // ERROR
    }
    return 0;
}

ssize_t SomiStreamBufWithCallback::flushoutput()
{
    const auto num = pptr() - pbase();
    const uint8_t* p = reinterpret_cast<const uint8_t*>(pbase());
    ssize_t _num;

    while ((_num = pptr() - pbase()) > 0)
    {
        ssize_t written = m_callback->onDataAvailable(p, static_cast<size_t>(_num));
        if (written <= 0)
            return traits_type::eof();

        pbump(static_cast<int>(-written));
        p += written;
    }
    return num;
}

SomiStreamWithCallback::SomiStreamWithCallback(SomiStreamCallback* callback)
: std::ostream(new SomiStreamBufWithCallback(callback))
{
}

SomiStreamWithCallback::~SomiStreamWithCallback()
{
    dynamic_cast<SomiStreamBufWithCallback*>(rdbuf())->close();
    delete rdbuf();
}
