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

#ifndef NSSOMI_NETWORK_STREAM_H
#define NSSOMI_NETWORK_STREAM_H

#include <somi/net/connection.h>
#include <memory>

namespace somi
{

namespace net
{

class streambuf final : public std::streambuf
{
public:
    explicit streambuf(std::unique_ptr<Connection> conn, size_t buffer_size = 4096)
    : conn_(conn.release())
    , free_conn_(true)
    , in_buffer_(buffer_size)
    , out_buffer_(buffer_size)
    {
        if (conn_ == nullptr)
        {
            throw std::invalid_argument("Connection cannot be null");
        }
        setg(in_buffer_.data(), in_buffer_.data(), in_buffer_.data());      // Input buffer empty
        setp(out_buffer_.data(), out_buffer_.data() + out_buffer_.size());  // Output buffer
    }

    explicit streambuf(Connection& conn, size_t buffer_size = 4096)
    : conn_(&conn)
    , free_conn_(false)
    , in_buffer_(buffer_size)
    , out_buffer_(buffer_size)
    {
        setg(in_buffer_.data(), in_buffer_.data(), in_buffer_.data());      // Input buffer empty
        setp(out_buffer_.data(), out_buffer_.data() + out_buffer_.size());  // Output buffer
    }

    ~streambuf() override
    {
        somi::net::streambuf::sync();  // Flush any remaining output
        if (free_conn_)
            delete conn_;
    }

protected:
    int_type underflow() override
    {
        if (gptr() < egptr())
        {  // If there's data in the buffer
            return traits_type::to_int_type(*gptr());
        }

        // Read from connection
        ssize_t bytes_read = conn_->read(in_buffer_.data(), in_buffer_.size());
        if (bytes_read <= 0)
        {
            return traits_type::eof();  // Error or EOF
        }

        setg(in_buffer_.data(), in_buffer_.data(), in_buffer_.data() + bytes_read);
        return traits_type::to_int_type(*gptr());
    }

    int_type overflow(int_type ch = traits_type::eof()) override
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

    int sync() override
    {
        if (flushoutput() == traits_type::eof())
        {
            return -1;
        }
        return 0;
    }

private:
    Connection* conn_;
    bool free_conn_;
    std::vector<char> in_buffer_;
    std::vector<char> out_buffer_;

    long flushoutput()
    {
        const long num = pptr() - pbase();
        uint8_t* p = reinterpret_cast<uint8_t*>(pbase());
        long _num;

        while ((_num = (pptr() - pbase())) > 0)
        {
            ssize_t written = conn_->write(reinterpret_cast<void*>(p), static_cast<size_t>(_num));
            if (written <= 0)
                return traits_type::eof();

            pbump(-static_cast<int>(written));
            p += written;
        }
        return num;
    }
};

class iostream : public std::iostream
{
public:
    explicit iostream(std::unique_ptr<Connection> conn) : std::iostream(&streambuf_), streambuf_(std::move(conn))
    {
    }

    explicit iostream(Connection& conn) : std::iostream(&streambuf_), streambuf_(conn)
    {
    }

private:
    streambuf streambuf_;
};

}
}
#endif  /// NSSOMI_NETWORK_STREAM_H