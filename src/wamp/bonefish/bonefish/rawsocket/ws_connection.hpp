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
#ifndef BONEFISH_WEBSOCKET_CONNECTION_HPP
#define BONEFISH_WEBSOCKET_CONNECTION_HPP

#include <bonefish/rawsocket/rawsocket_connection.hpp>
#include <bonefish/websocket/websocket_protocol.hpp>
#include <boost/asio/use_future.hpp>
#include <boost/beast/websocket/stream.hpp>
#include <set>
#include <sstream>

namespace bonefish
{

template<typename T>
class ws_connection : public rawsocket_connection
{
public:
    ws_connection() = delete;
    ws_connection(T&& socket);
    virtual ~ws_connection() override;

    virtual void async_handshake() override;
    virtual void async_receive() override;
    virtual std::future<void> async_close() override;

    virtual void async_read(void* data, size_t length, const read_handler& handler) override;

    virtual void write(
        const void* data, size_t length, std::chrono::milliseconds timeout, boost::system::error_code& error_code) override;

    virtual bool send_message(const char* message, size_t length) override;
    virtual bool send_handshake(uint32_t capabilities) override;

protected:
    void async_ws_handshake();
    void async_ws_accept();

    boost::beast::http::request<boost::beast::http::string_body> m_req;
    std::set<std::string> m_req_ws_protocols;
    std::string m_selected_protocol;
    // IP из заголовка X-Forwarded-For, если он передан прокси
    std::string m_forwarded_for;

    boost::beast::websocket::stream<T> m_ws;

    boost::beast::flat_buffer m_ws_buffer;

private:
    void handle_ws_accept(const boost::beast::error_code& error_code);
};

template<typename T>
inline ws_connection<T>::ws_connection(T&& socket) : rawsocket_connection()
                                                   , m_ws(std::move(socket))
{
    m_ws.set_option(boost::beast::websocket::stream_base::timeout::suggested(boost::beast::role_type::server));
    // boost::beast::get_lowest_layer(m_ws).expires_after(std::chrono::seconds(30));
}

template<typename T>
inline ws_connection<T>::~ws_connection()
{
    if (m_ws.is_open())
    {
        boost::beast::error_code ec;
        boost::beast::get_lowest_layer(m_ws).close(ec);
        BONEFISH_TRACE("connection forced close: %1%", ec);
    }
}

template<typename T>
inline void ws_connection<T>::async_handshake()
{
    async_ws_handshake();
}

template<typename T>
inline void ws_connection<T>::handle_ws_accept(const boost::beast::error_code& error_code)
{
    m_req = {};
    if (error_code)
    {
        handle_system_error(error_code);
        return;
    }

    if (m_selected_protocol == WAMPV2_JSON_SUBPROTOCOL)
    {
        m_selected_serializer = wamp_serializer_type::JSON;
        m_capabilities |= htonl(((uint32_t) 1) << 16);
    }
    else if (m_selected_protocol == WAMPV2_MSGPACK_SUBPROTOCOL)
    {
        m_selected_serializer = wamp_serializer_type::MSGPACK;
        m_capabilities |= htonl(((uint32_t) 2) << 16);
    }

    m_capabilities |= htonl(((uint32_t) 0x7F) << 24);
    receive_handshake_handler({}, sizeof(m_capabilities));
}

template<typename T>
inline void ws_connection<T>::async_ws_accept()
{
    auto weak_self = weak_from_this();

    auto decorator = [weak_self](boost::beast::websocket::response_type& res)
    {
        auto shared_self = std::static_pointer_cast<ws_connection<T>>(weak_self.lock());
        if (shared_self)
        {
            if (shared_self->m_req_ws_protocols.count(WAMPV2_MSGPACK_SUBPROTOCOL))
            {
                shared_self->m_selected_protocol = WAMPV2_MSGPACK_SUBPROTOCOL;
                res.set(boost::beast::http::field::sec_websocket_protocol, WAMPV2_MSGPACK_SUBPROTOCOL);
            }
            else if (shared_self->m_req_ws_protocols.count(WAMPV2_JSON_SUBPROTOCOL))
            {
                shared_self->m_selected_protocol = WAMPV2_JSON_SUBPROTOCOL;
                res.set(boost::beast::http::field::sec_websocket_protocol, WAMPV2_JSON_SUBPROTOCOL);
            }
            else
            {
                res.result(boost::beast::http::status::bad_request);
                res.body() = "Unsupported WebSocket Subprotocol";
                res.prepare_payload();
            }
        }
    };

    auto handler = [weak_self](const boost::beast::error_code& error_code)
    {
        auto shared_self = std::static_pointer_cast<ws_connection<T>>(weak_self.lock());
        if (shared_self)
        {
            shared_self->handle_ws_accept(error_code);
        }
    };

    m_ws.set_option(boost::beast::websocket::stream_base::decorator(decorator));
    m_ws.async_accept(m_req, handler);
}

template<typename T>
inline void ws_connection<T>::async_ws_handshake()
{
    auto weak_self = weak_from_this();

    auto handler = [weak_self](const boost::beast::error_code& ec, std::size_t bytes)
    {
        auto shared_self = std::static_pointer_cast<ws_connection<T>>(weak_self.lock());
        if (shared_self)
        {
            if (ec)
            {
                shared_self->handle_system_error(ec);
                return;
            }

            shared_self->m_ws_buffer.consume(bytes);
            if (boost::beast::websocket::is_upgrade(shared_self->m_req))
            {
                boost::beast::http::token_list protocols{
                    shared_self->m_req[boost::beast::http::field::sec_websocket_protocol]
                };
                shared_self->m_req_ws_protocols.insert(protocols.begin(), protocols.end());

                if (shared_self->m_req.count("X-Forwarded-For"))
                {
                    shared_self->m_forwarded_for = std::string{ shared_self->m_req["X-Forwarded-For"] };
                }

                if (bonefish::trace::is_enabled())
                {
                    std::stringstream ss;
                    ss << shared_self->m_req;
                    BONEFISH_TRACE("http request: %1%", ss.str());

                    if (shared_self->m_req_ws_protocols.size())
                    {
                        for (const auto& p : shared_self->m_req_ws_protocols)
                            BONEFISH_TRACE("sec_websocket_protocol: %1%", p);
                    }
                    else
                    {
                        BONEFISH_TRACE("no Sec-WebSocket-Protocol");
                    }
                }
            }

            shared_self->async_ws_accept();
        }
    };

    m_req = {};
    boost::beast::http::async_read(m_ws.next_layer(), m_ws_buffer, m_req, handler);
}

template<typename T>
void ws_connection<T>::async_receive()
{
    auto weak_self = weak_from_this();

    auto handler = [weak_self](const boost::beast::error_code& ec, std::size_t bytes)
    {
        auto shared_self = std::static_pointer_cast<ws_connection<T>>(weak_self.lock());
        if (shared_self)
        {
            if (ec)
            {
                shared_self->handle_system_error(ec);
                return;
            }
            shared_self->m_message_buffer.resize(bytes);
            boost::asio::buffer_copy(boost::asio::buffer(shared_self->m_message_buffer), shared_self->m_ws_buffer.data());
            shared_self->m_ws_buffer.consume(bytes);
            shared_self->receive_message_body_handler(ec, bytes);
        }
    };

    m_ws.async_read(m_ws_buffer, handler);
}

template<typename T>
void ws_connection<T>::async_read(void* data, size_t length, const read_handler& handler)
{
    auto weak_self = weak_from_this();

    auto handler_ = [weak_self, handler, data, length](const boost::beast::error_code& ec, std::size_t bytes)
    {
        auto shared_self = std::static_pointer_cast<ws_connection<T>>(weak_self.lock());
        if (shared_self)
        {
            if (ec)
            {
                handler(ec, 0);
                return;
            }
            if (length > bytes)
            {
                BONEFISH_TRACE("async_read wait %1% bytes received %2%", length % bytes);
                handler(boost::asio::error::message_size, bytes);
                return;
            }
            boost::asio::buffer_copy(boost::asio::buffer(data, length), shared_self->m_ws_buffer.data());
            shared_self->m_ws_buffer.consume(length);
            handler(ec, length);
        }
    };

    m_ws.async_read(m_ws_buffer, handler_);
}

template<typename T>
std::future<void> ws_connection<T>::async_close()
{
    if (!m_ws.is_open())
    {
        std::promise<void> prom;
        prom.set_value();
        return prom.get_future();
    }

    boost::beast::websocket::close_reason reason(boost::beast::websocket::close_code::normal);
    return m_ws.async_close(reason, boost::asio::use_future);
}

template<typename T>
void ws_connection<T>::write(
    const void* data, size_t length, std::chrono::milliseconds timeout, boost::system::error_code& error_code)
{
    if (m_selected_serializer == wamp_serializer_type::MSGPACK)
    {
        m_ws.binary(true);
    }
    else
    {
        m_ws.text(true);
    }
    m_ws.write(boost::asio::buffer(data, length), error_code);
}

template<typename T>
bool ws_connection<T>::send_message(const char* message, size_t length)
{
    boost::system::error_code error_code;

    // write the message
    write(message, length, m_send_timeout, error_code);
    if (error_code)
    {
        handle_system_error(error_code);
        return false;
    }

    return true;
}

template<typename T>
bool ws_connection<T>::send_handshake(uint32_t capabilities)
{
    return true;
}

}  // namespace bonefish

#endif  // BONEFISH_WEBSOCKET_CONNECTION_HPP
