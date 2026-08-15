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