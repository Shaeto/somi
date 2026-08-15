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

#include <bonefish/rawsocket/uds_ws_listener.hpp>
#include <bonefish/rawsocket/uds_ws_connection.hpp>

#include <unistd.h>

namespace bonefish {

uds_ws_listener::uds_ws_listener(
        boost::asio::io_context& io_service,
        const std::string& path)
    : rawsocket_listener(io_service)
    , m_socket(io_service)
    , m_acceptor(io_service)
    , m_endpoint(path)
{
}

uds_ws_listener::~uds_ws_listener()
{
    uds_ws_listener::stop_listening();
}

void uds_ws_listener::start_listening()
{
    assert(get_error_handler());
    assert(get_accept_handler());

    if (is_listening()) {
        return;
    }

    unlink(m_endpoint.path().c_str());
    m_acceptor.open(m_endpoint.protocol());
    m_acceptor.set_option(
           boost::asio::local::stream_protocol::acceptor::reuse_address(true));
    m_acceptor.bind(m_endpoint);
    m_acceptor.listen();

    set_listening(true);
    async_accept();
}

void uds_ws_listener::stop_listening()
{
    if (!is_listening()) {
        return;
    }

    m_acceptor.close();
    set_listening(false);
}

std::shared_ptr<rawsocket_connection> uds_ws_listener::create_connection()
{
    return std::make_shared<uds_ws_connection>(std::move(m_socket));
}

somi::net::Address uds_ws_listener::url() const
{
    boost::system::error_code ec;
    boost::asio::local::stream_protocol::endpoint ep = m_acceptor.local_endpoint(ec);
    somi::net::Address u;
    if (ec)
        return u;
    u.scheme(somi::net::Scheme::Type::wsunix);
    u.host(ep.path());
    return u;
}

void uds_ws_listener::async_accept()
{
    m_acceptor.async_accept(m_socket,
            std::bind(&rawsocket_listener::handle_accept,
                    shared_from_this(),
                    std::placeholders::_1));
}

} // namespace bonefish
