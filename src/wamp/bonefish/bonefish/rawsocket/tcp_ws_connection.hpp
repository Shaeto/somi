/**
 *  Copyright (C) 2015 Topology LP
 *  Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *    re-implemented for boost::beast::websocket
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 */

#ifndef BONEFISH_TCP_WEBSOCKET_CONNECTION_HPP
#define BONEFISH_TCP_WEBSOCKET_CONNECTION_HPP

#include <bonefish/rawsocket/ws_connection.hpp>

#include <boost/asio/buffer.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/read.hpp>
#include <boost/asio/write.hpp>

namespace bonefish {

class tcp_ws_connection :
        public ws_connection<boost::asio::ip::tcp::socket>
{
public:
    tcp_ws_connection(boost::asio::ip::tcp::socket&& socket);
    virtual ~tcp_ws_connection() override;

    virtual std::string get_remote_addr() const override;
};

inline tcp_ws_connection::tcp_ws_connection(boost::asio::ip::tcp::socket&& socket)
    : ws_connection<boost::asio::ip::tcp::socket>(std::move(socket))
{
    // Disable Nagle algorithm to get lower latency (and lower throughput).
    m_ws.next_layer().set_option(boost::asio::ip::tcp::no_delay(true));
}

inline tcp_ws_connection::~tcp_ws_connection()
{
}

std::string tcp_ws_connection::get_remote_addr() const
{
    if (!m_forwarded_for.empty())
        return m_forwarded_for;
    boost::system::error_code ec;
    auto ep = boost::beast::get_lowest_layer(m_ws).remote_endpoint(ec);
    if (ec)
        return "";
    return ep.address().to_string();
}

} // namespace bonefish

#endif // BONEFISH_TCP_WEBSOCKET_CONNECTION_HPP
