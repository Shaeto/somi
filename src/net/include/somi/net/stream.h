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