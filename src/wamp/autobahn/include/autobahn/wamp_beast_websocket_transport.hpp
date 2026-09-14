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

#ifndef AUTOBAHN_BEAST_WEBSOCKET_TRANSPORT_HPP
#define AUTOBAHN_BEAST_WEBSOCKET_TRANSPORT_HPP

#include <somi/net/address.h>

#include <autobahn/boost_config.hpp>
#include <autobahn/wamp_websocket_transport.hpp>

#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>

namespace autobahn
{

/*!
 * A transport that provides websocket support using boost::beast::websocket
 */
template<typename Stream>
class wamp_beast_websocket_transport : public wamp_websocket_transport
{
public:
    using endpoint_type = typename Stream::endpoint_type;

public:
    wamp_beast_websocket_transport() = delete;
    wamp_beast_websocket_transport(boost::asio::io_context& io_service, somi::net::Address uri, bool debug_enabled = false);

    virtual ~wamp_beast_websocket_transport() override;

    virtual bool is_connected() const override;

private:
    virtual bool is_open() const override;
    virtual void close() override;
    virtual void async_connect(const std::string& uri, boost::promise<void>& connect_promise) override;
    virtual void write(void const* payload, size_t len) override;

private:
    void on_connect(boost::beast::error_code ec);
    void async_read();

private:
    // контекст ASIO
    boost::asio::io_context& m_io;
    // поток для работы через WEBSOCKET
    boost::beast::websocket::stream<Stream> m_ws;
    // разрешитель сетевого имени нужен только для tcp
    std::unique_ptr<boost::asio::ip::tcp::resolver> m_resolver;
    // адрес сервера маршрутизатора
    somi::net::Address m_uri;
    // буфер накопления данных входящего сообщения
    boost::beast::flat_buffer m_ws_buffer;
    // признак завершения сессии WAMP
    std::atomic<bool> m_done;
};

}  // namespace autobahn

#include "wamp_beast_websocket_transport.ipp"
#endif  // AUTOBAHN_BEAST_WEBSOCKET_TRANSPORT_HPP