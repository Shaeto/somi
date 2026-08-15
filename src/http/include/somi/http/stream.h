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

#ifndef NSSOMI_HTTP_STREAM_H
#define NSSOMI_HTTP_STREAM_H

#include <somi/net/connection.h>

#include <boost/beast/http.hpp>

namespace somi
{

namespace http
{

class stream_sync
{
public:
    stream_sync(somi::net::Connection& con_) : con(con_)
    {
    }

    template<class MutableBufferSequence>
    std::size_t read_some(MutableBufferSequence const& buffers)
    {
        boost::system::error_code ec;
        auto bytes = read_some(buffers, ec);
        if (ec)
            throw boost::system::system_error{ ec };
        return bytes;
    }

    template<class MutableBufferSequence>
    std::size_t read_some(MutableBufferSequence const& buffers, boost::system::error_code& ec)
    {
        if (buffers.size() == 0)
            return 0;

        std::vector<char> buf(buffers.size());

        ssize_t avail = con.read(buf.data(), buf.size());
        if (avail <= 0)
        {
            ec = boost::asio::error::eof;
            return 0;
        }
        ec = {};
        return boost::asio::buffer_copy(buffers, boost::asio::const_buffer(buf.data(), avail));
    }

    template<class ConstBufferSequence>
    std::size_t write_some(ConstBufferSequence const& buffers)
    {
        boost::system::error_code ec;
        auto bytes_written = write_some(buffers, ec);
        if (ec)
            throw boost::system::system_error{ ec };
        return bytes_written;
    }

    template<class ConstBufferSequence>
    std::size_t write_some(ConstBufferSequence const& buffers, boost::system::error_code& ec)
    {
        std::size_t total_written = 0;
        for (auto const& buffer : buffers)
        {
            // наша реализация connection гарантирует отправку всего пакета
            if (con.write(const_cast<void*>(buffer.data()), buffer.size()) != buffer.size())
            {
                ec = boost::asio::error::connection_reset;
                return total_written;
            }
            total_written += buffer.size();
        }
        ec = {};  // Success
        return total_written;
    }

protected:
    somi::net::Connection& con;
};

}
}
#endif  /// NSSOMI_HTTP_STREAM_H