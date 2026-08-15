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

#ifndef BONEFISH_UDS_WEBSOCKET_CONNECTION_HPP
#define BONEFISH_UDS_WEBSOCKET_CONNECTION_HPP

#include <bonefish/rawsocket/ws_connection.hpp>

namespace bonefish
{

class uds_ws_connection : public ws_connection<boost::asio::local::stream_protocol::socket>
{
public:
    uds_ws_connection(boost::asio::local::stream_protocol::socket&& socket);
    virtual ~uds_ws_connection() override;

    virtual std::string get_remote_addr() const override;
};

inline uds_ws_connection::uds_ws_connection(boost::asio::local::stream_protocol::socket&& socket)
: ws_connection(std::move(socket))
{
}

inline uds_ws_connection::~uds_ws_connection()
{
}

std::string uds_ws_connection::get_remote_addr() const
{
    return m_forwarded_for;
}

}  // namespace bonefish

#endif  // BONEFISH_UDS_WEBSOCKET_CONNECTION_HPP
