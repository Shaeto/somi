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

#ifndef NSSOMI_BASE_STDIOBUF_H
#define NSSOMI_BASE_STDIOBUF_H

#include <iostream>
#include <streambuf>

#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif
#ifdef HAVE_IO_H
#include <io.h>  /* for access() on Win32 */
#endif

namespace somi
{
class stdiobuf;
class ostream;
}

class somi::stdiobuf : public std::streambuf
{
private:
    int m_mode;
    int m_filedes;

    stdiobuf(const stdiobuf&);
    stdiobuf& operator=(const stdiobuf&);

    static const int s_buf_size = 4092;
    static const int s_pback_size = 4;
    char buffer[s_buf_size];

    void init(int fd, int mode)
    {
        m_filedes = fd;
        if (m_filedes >= 0)
        {
            m_mode = mode;
        }

        setg (buffer + s_pback_size,
              buffer + s_pback_size,
              buffer + s_pback_size);

        setp (buffer, buffer + s_buf_size - 1);
    }

    int flushoutput()
    {
        if (!(m_mode & std::ios::out) || !is_open()) return EOF;
        const int num = pptr()-pbase();
        const uint8_t *p = reinterpret_cast<const uint8_t *> (pbase());
        int _num;

        while ( (_num = pptr() - pbase()) > 0 )
        {
            int written = ::write(m_filedes, p, _num);
            if ( written <= 0 )
            {
                return EOF;
            }
            pbump(-written);
            p += written;
        }
        return num;
    }

public:
    stdiobuf(FILE* f, int mode) : m_mode(0), m_filedes(-1)
    {
        init(fileno(f), mode);
    }
    stdiobuf(int fd, int mode) : m_mode(0), m_filedes(-1)
    {
        init(fd, mode);
    }

    bool is_open() const
    {
        return m_filedes >= 0;
    }

    void close()
    {
        if (is_open())
        {
            this->sync();
        }
        m_filedes = -1;
        m_mode = 0;
    }

    ~stdiobuf()
    {
        close();
    }

protected:
    std::streamsize xsputn( const char_type* s, std::streamsize count ) override
    {
        int r1 = flushoutput();
        if (r1 == EOF)
            return EOF;

        int r2 = ::write(m_filedes, reinterpret_cast<const void *> (s), count);
        if (r2 == EOF)
            return EOF;

        return r1 + r2;
    }

    int_type overflow( int_type ch ) override
    {
        if (!(m_mode & std::ios::out) || !is_open()) return EOF;

        if (ch != EOF)
        {
            *pptr() = ch;
            pbump(1);
        }

        if (flushoutput() == EOF)
        {
            return -1; // ERROR
        }
        return ch;
    }

    int sync() override
    {
        if (flushoutput() == EOF)
        {
            return -1;
        }
        return 0;
    }
};

class somi::ostream : public std::ostream
{
public:
    ostream(FILE* f, int mode) : std::ios(0), std::ostream(new somi::stdiobuf(f, mode)) {}
    ostream(int fd, int mode) : std::ios(0), std::ostream(new somi::stdiobuf(fd, mode)) {}
    virtual ~ostream()
    {
        delete rdbuf();
    }
protected:
private:
};

#endif /// NSSOMI_BASE_STDIOBUF_H