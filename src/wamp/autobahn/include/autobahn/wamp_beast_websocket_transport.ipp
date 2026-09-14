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

namespace autobahn
{

template<typename Stream>
inline wamp_beast_websocket_transport<Stream>::wamp_beast_websocket_transport(
    boost::asio::io_context& io_service, somi::net::Address uri, bool debug_enabled)
: wamp_websocket_transport(uri, debug_enabled)
, m_io(io_service)
, m_ws(io_service)
, m_resolver()
, m_uri(std::move(uri))
, m_ws_buffer()
, m_done(true)
{
}

template<typename Stream>
inline wamp_beast_websocket_transport<Stream>::~wamp_beast_websocket_transport()
{
}

template<typename Stream>
inline bool wamp_beast_websocket_transport<Stream>::is_connected() const
{
    return m_ws.is_open() && !m_done;
}

template<typename Stream>
inline bool wamp_beast_websocket_transport<Stream>::is_open() const
{
    return m_ws.is_open();
}

template<typename Stream>
inline void wamp_beast_websocket_transport<Stream>::close()
{
    m_done = true;

    if (m_ws.is_open())
    {
        boost::beast::error_code ec;
        m_ws.close(boost::beast::websocket::close_code::normal /*::going_away*/, ec);
        if (ec)
        {
            // BONEFISH_TRACE("connection closed: %1%", ec);
        }
    }
}

template<typename Stream>
inline void wamp_beast_websocket_transport<Stream>::on_connect(boost::beast::error_code ec)
{
    if (ec)
    {
        m_connect.set_exception(std::runtime_error(ec.message()));
        return;
    }

    m_ws.set_option(boost::beast::websocket::stream_base::timeout::suggested(boost::beast::role_type::client));

    std::string protocols = "wamp.2.msgpack,wamp.2.json";
    m_ws.set_option(boost::beast::websocket::stream_base::decorator(
        [protocols](boost::beast::websocket::request_type& req)
        {
            req.set(boost::beast::http::field::sec_websocket_protocol, protocols);
        }));

    // Формируем поле Host для WebSocket-хэндшейка
    std::string handshake_host = "localhost";
    std::string handshake_path = m_uri.path().toString();
    if (handshake_path.empty())
        handshake_path = "/";

    if constexpr (std::is_same_v<Stream, boost::asio::ip::tcp::socket>)
    {
        handshake_host = m_uri.host().toString() + ":" + std::to_string(m_uri.tcp_port());
    }

    auto weak_self(weak_from_this());

    m_ws.async_handshake(handshake_host,
        handshake_path,
        [this, weak_self](boost::beast::error_code ec_)
        {
            auto shared_self = weak_self.lock();
            if (shared_self)
            {
                if (ec_)
                {
                    m_connect.set_exception(std::runtime_error(ec_.message()));
                    return;
                }

                m_done = false;
                m_connect.set_value();
                async_read();
            }
        });
}

template<typename Stream>
inline void wamp_beast_websocket_transport<Stream>::async_connect([[maybe_unused]] const std::string& uri, [[maybe_unused]] boost::promise<void>& connect_promise)
{
    // Проверяем на этапе компиляции, нужен ли сетевой резолвер (для TCP нужен, для UDS — нет)
    if constexpr (std::is_same_v<Stream, boost::asio::ip::tcp::socket>)
    {
        int port = m_uri.tcp_port();
        std::string service;
        if (port > 0)
            service = std::to_string(port);
        m_resolver = std::make_unique<boost::asio::ip::tcp::resolver>(boost::asio::make_strand(m_io));

        std::weak_ptr<wamp_beast_websocket_transport<Stream>> weak_self
            = std::static_pointer_cast<wamp_beast_websocket_transport<Stream>>(shared_from_this());

        m_resolver->async_resolve(m_uri.host().tcp_hostname(),
            service,
            [this, weak_self](const boost::system::error_code& ec, boost::asio::ip::tcp::resolver::results_type endpoints)
            {
                auto shared_self = weak_self.lock();
                if (shared_self)
                {
                    // узнали адреc ?
                    if (ec)
                    {
                        on_connect(ec);
                        return;
                    }

                    boost::beast::get_lowest_layer(m_ws).async_connect(*endpoints.begin(),
                        [this, weak_self](boost::system::error_code ec_)
                        {
                            auto shared_self_ = weak_self.lock();
                            if (shared_self_)
                            {
                                on_connect(ec_);
                            }
                        });
                }
            });
    }
    else
    {
        // Для Unix Domain Sockets эндпоинт создается напрямую из пути к файлу сокета
        endpoint_type ep(m_uri.host().toString());
        boost::beast::get_lowest_layer(m_ws).async_connect(
            ep, std::bind(&wamp_beast_websocket_transport::on_connect, this, std::placeholders::_1));
    }
}

template<typename Stream>
inline void wamp_beast_websocket_transport<Stream>::async_read()
{
    std::weak_ptr<wamp_beast_websocket_transport<Stream>> weak_self
        = std::static_pointer_cast<wamp_beast_websocket_transport<Stream>>(shared_from_this());

    m_ws.async_read(m_ws_buffer,
        [this, weak_self](boost::beast::error_code ec, std::size_t bytes_read)
        {
            auto shared_self = weak_self.lock();
            if (shared_self)
            {
                if (ec)
                {
                    if (ec == boost::beast::websocket::error::closed)
                    {
                        // std::cout << "Соединение закрыто сервером." << std::endl;
                        return;
                    }
                    // std::cerr << "Ошибка чтения: " << ec.message() << std::endl;
                    return;
                }

                // Обрабатываем полученное сообщение
                receive_message(std::string(boost::asio::buffer_cast<const char*>(m_ws_buffer.data()), bytes_read));

                // Очищаем буфер для следующего чтения
                m_ws_buffer.consume(bytes_read);

                // Запускаем ожидание следующего сообщения
                async_read();
            }
        });
}

template<typename Stream>
inline void wamp_beast_websocket_transport<Stream>::write(void const* payload, size_t len)
{
    // m_ws.binary(m_selected_serializer == wamp_serializer_type::MSGPACK);
    boost::beast::error_code ec;
    m_ws.binary(true);
    m_ws.write(boost::asio::buffer(payload, len), ec);
    if (ec)
    {
        m_done = true;
    }
}

}  // namespace autobahn
