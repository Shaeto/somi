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
        return boost::asio::buffer_copy(buffers, boost::asio::const_buffer(buf.data(), static_cast<size_t>(avail)));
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
            ssize_t written = con.write(const_cast<void*>(buffer.data()), buffer.size());
            // наша реализация connection гарантирует отправку всего пакета
            if (written < 0 || static_cast<size_t>(written) != buffer.size())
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