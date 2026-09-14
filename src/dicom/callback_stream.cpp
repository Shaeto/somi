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
