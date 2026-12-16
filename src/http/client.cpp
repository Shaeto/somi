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

#include <somi/config.h>
#include <somi/error.h>
#include <somi/http/error.h>
#include <somi/http/client.h>
#include <somi/http/stream.h>
#include <somi/net/sock/connector.h>
#include <somi/net/ssl/connection.h>
#include <somi/net/ssl/layer.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/dcmlayer.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <boost/asio/buffer.hpp>
#include <boost/beast/core/detail/config.hpp>
#include <boost/beast/core/detail/impl/temporary_buffer.ipp>
#include <boost/beast/core/flat_buffer.hpp>
#include <boost/beast/core/impl/buffers_cat.hpp>
#include <boost/beast/core/impl/buffers_prefix.hpp>
#include <boost/beast/core/impl/buffers_suffix.hpp>
#include <boost/beast/core/impl/flat_buffer.hpp>
#include <boost/beast/core/impl/read_size.hpp>
#include <boost/beast/core/impl/string.ipp>
#include <boost/beast/http/field.hpp>
#include <boost/beast/http/fields.hpp>
#include <boost/beast/http/impl/basic_parser.hpp>
#include <boost/beast/http/impl/basic_parser.ipp>
#include <boost/beast/http/impl/error.ipp>
#include <boost/beast/http/impl/fields.hpp>
#include <boost/beast/http/impl/message.hpp>
#include <boost/beast/http/impl/parser.hpp>
#include <boost/beast/http/impl/read.hpp>
#include <boost/beast/http/impl/serializer.hpp>
#include <boost/beast/http/impl/verb.ipp>
#include <boost/beast/http/impl/write.hpp>
#include <boost/beast/http/message.hpp>
#include <boost/beast/http/serializer.hpp>
#include <boost/beast/http/string_body.hpp>
#include <boost/beast/http/verb.hpp>
#include <boost/intrusive/detail/algo_type.hpp>
#include <boost/intrusive/detail/list_iterator.hpp>
#include <boost/intrusive/detail/tree_iterator.hpp>
#include <boost/intrusive/link_mode.hpp>
#include <boost/move/detail/addressof.hpp>
#include <boost/move/utility_core.hpp>
#include <boost/mp11/detail/mp_with_index.hpp>
#include <boost/smart_ptr/make_unique.hpp>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/net/layer.h>
#include <somi/net/profile.h>
#include <somi/net/tcp/connection.h>
#include <string>
#include <string_view>
#include <exception>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace somi
{

namespace http
{

constexpr std::string_view AGENT = "NS-SOMI/" NSSOMI_VERSION_STRING;

Client::Client()
{
}

Client::~Client()
{
}

OFCondition Client::open(const somi::net::Address& calledAddress, unsigned int connectTimeout, unsigned int transferTimeout)
{
    somi::net::TLSConnectionProfile profile;

    return open(calledAddress, profile, connectTimeout, transferTimeout);
}

OFCondition Client::open(const somi::net::Address& calledAddress,
    somi::net::TLSConnectionProfile& profile,
    unsigned int connectTimeout,
    unsigned int transferTimeout)
{
    // класс - посредник создания первичного TCP подключения
    somi::net::SocketTCPLazyConnector stc(connectTimeout,
        transferTimeout,
        [&profile]([[maybe_unused]] const somi::net::Address& calling,
            const somi::net::Address& called,
            DcmNativeSocketType sock,
            unsigned int transferTimeout_,
            std::unique_ptr<somi::net::Connection>& con) -> OFCondition
        {
            // этап второй, первичное подключение свершилось, время использовать профиль TLS,
            // если он необходим
            if (!called.isSecure())
            {
                // это TCP подключение

                // создаем долгоживущий экземпляр класса сетевого уровня
                std::shared_ptr<somi::net::Layer> layer = std::make_shared<somi::net::Layer>();
                if (layer == nullptr)
                    return EC_MemoryExhausted;
                // запрашиваем экземпляр класса транспортного уровня DCMTK
                std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, false));
                if (tcon == nullptr)
                    return EC_IllegalParameter;
                // преобразуем его в транспортный класс соединения СОМИ
                con = std::make_unique<somi::net::ConnectionTCP>(transferTimeout_, layer, std::move(tcon));
                if (con == nullptr)
                    return EC_MemoryExhausted;
                return EC_Normal;
            }

            // это TLS подключение, создаём класс надлежащего транспортного уровня и
            // заполняем его свойства согласно профиля
            T_ASC_NetworkRole role = NET_REQUESTOR;

            // создаём долгоживущий экземпляр класса сетевого уровня SSL, инициализацию начальных случайных данных оставляем на
            // openssl
            std::shared_ptr<somi::net::LayerSSL> layer = std::make_shared<somi::net::LayerSSL>(role, nullptr, false);
            if (layer == nullptr)
                return EC_MemoryExhausted;

            // настраиваем состояние класса
            OFCondition cond = layer->configure(profile);
            if (cond.bad())
                return cond;

            // запрашиваем у объекта уровня создание экземпляра класса транспортного соединения DCMTK
            std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, true));
            if (tcon == nullptr)
                return EC_IllegalParameter;

            // преобразуем его в экземпляр подключения СОМИ
            con = std::make_unique<somi::net::ConnectionSSL>(transferTimeout_, layer, std::move(tcon));
            if (con == nullptr)
                return EC_MemoryExhausted;

            return EC_Normal;
        });

    // этап первый и второй (смотри выше), запрашиваем подключение
    std::unique_ptr<somi::net::Connection> con;
    somi::net::Address callingAddress;

    OFCondition cond = stc.connect(callingAddress, calledAddress, nullptr, con);
    if (cond.bad())
        return cond;

    // транспортное подключение создано
    m_con = std::move(con);
    return EC_Normal;
}

OFCondition Client::req_get(Method method,
    const somi::net::Address& url,
    const std::vector<std::pair<std::string, std::string>>& headers,
    std::function<void(unsigned int result_code, const std::string& content_type, std::string&& response_body)> reader)
{
    if (m_con == nullptr)
        return EC_IllegalCall;

    try
    {
        std::string target = url.path().toString();

        boost::beast::http::verb method_;
        switch (method)
        {
            case Method::Get:
                method_ = boost::beast::http::verb::get;
                break;
            case Method::Delete:
                method_ = boost::beast::http::verb::delete_;
                break;
            default:
                return EC_IllegalCall;
        }
        boost::beast::http::request<boost::beast::http::string_body> req{ method_, target, 11 };

        std::string host = url.host().toString();
        int port = url.tcp_port();
        if (port > 0)
        {
            host += ":" + std::to_string(port);
        }
        for (const auto& [name, value] : headers)
        {
            req.set(name, value);
        }
        req.set(boost::beast::http::field::host, host);
        req.set(boost::beast::http::field::user_agent, somi::http::AGENT);

        std::unique_lock lock(m_mutex);
        // создаём класс-обёртку для потока понятного boost::beast
        somi::http::stream_sync stream(*m_con);

        // посылаем HTTP запрос
        boost::beast::http::write(stream, req);

        // буфер для операций ввода/вывода
        boost::beast::flat_buffer buffer;
        // контейнер для ответа
        boost::beast::http::response<boost::beast::http::string_body> res;
        // получаем HTTP ответ
        boost::beast::http::read(stream, buffer, res);
        if (reader)
        {
            std::string content_type;
            auto ith = res.find(boost::beast::http::field::content_type);
            if (ith != res.end())
            {
                content_type = ith->value();
            }
            reader(res.result_int(), content_type, std::move(res.body()));
        }
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(OFM_somihttp, ESOMI_HTTPCond_Error, OF_error, e.what());
    }
    return EC_Normal;
}

OFCondition Client::req_set(Method method,
    const somi::net::Address& url,
    const std::vector<std::pair<std::string, std::string>>& headers,
    const std::string& req_content_type,
    const std::string& req_body,
    std::function<void(unsigned int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader)
{
    if (m_con == nullptr)
        return EC_IllegalCall;

    try
    {
        std::string target = url.path().toString();

        boost::beast::http::verb method_;
        switch (method)
        {
            case Method::Put:
                method_ = boost::beast::http::verb::put;
                break;
            case Method::Post:
                method_ = boost::beast::http::verb::post;
                break;
            default:
                return EC_IllegalCall;
        }
        boost::beast::http::request<boost::beast::http::string_body> req{ method_, target, 11 };

        std::string host = url.host().toString();
        int port = url.tcp_port();
        if (port > 0)
        {
            host += ":" + std::to_string(port);
        }
        for (const auto& [name, value] : headers)
        {
            req.set(name, value);
        }
        req.set(boost::beast::http::field::host, host);
        req.set(boost::beast::http::field::user_agent, somi::http::AGENT);
        if (!req_content_type.empty())
            req.set(boost::beast::http::field::content_type, req_content_type);

        req.body() = req_body;
        req.prepare_payload();

        std::unique_lock lock(m_mutex);

        // создаём класс-обёртку для потока понятного boost::beast
        somi::http::stream_sync stream(*m_con);

        // посылаем HTTP запрос
        boost::beast::http::write(stream, req);

        // буфер для операций ввода/вывода
        boost::beast::flat_buffer buffer;
        // контейнер для ответа
        boost::beast::http::response<boost::beast::http::string_body> res;
        // получаем HTTP ответ
        boost::beast::http::read(stream, buffer, res);
        if (reader)
        {
            std::string content_type;
            auto ith = res.find(boost::beast::http::field::content_type);
            if (ith != res.end())
            {
                content_type = ith->value();
            }
            reader(res.result_int(), content_type, std::move(res.body()));
        }
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(OFM_somihttp, ESOMI_HTTPCond_Error, OF_error, e.what());
    }
    return EC_Normal;
}

void Client::getPeerStatistics(uint64_t& bytesReceived, uint64_t& bytesSent) const
{
    if (m_con != nullptr)
    {
        m_con->getPeerStatistics(&bytesReceived, &bytesSent);
    }
    else
    {
        bytesReceived = 0;
        bytesSent = 0;
    }
}

void Client::close()
{
    m_con.reset();
}

}
}
