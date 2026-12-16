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

#ifndef NSSOMI_HTTP_CLIENT_H
#define NSSOMI_HTTP_CLIENT_H

#include <somi/net/connection.h>
#include <somi/net/profile.h>

#include <dcmtk/ofstd/ofcond.h>

#include <memory>
#include <mutex>

namespace somi
{

namespace http
{

class Client
{
public:
    Client();

    virtual ~Client();

    // создание подключения к HTTP сервису
    OFCondition open(const somi::net::Address& calledAddress, unsigned int connectTimeout, unsigned int transferTimeout);

    // создание подключения к HTTP сервису используя TLS
    OFCondition open(const somi::net::Address& calledAddress,
        somi::net::TLSConnectionProfile& profile,
        unsigned int connectTimeout,
        unsigned int transferTimeout);

    void close();

    OFCondition get(const somi::net::Address& url,
        std::function<void(unsigned int result_code, const std::string& content_type, std::string&& response_body)> reader)
    {
        return get(url, {}, reader);
    }

    virtual OFCondition get(const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        std::function<void(unsigned int result_code, const std::string& content_type, std::string&& response_body)> reader)
    {
        return req_get(Method::Get, url, headers, reader);
    }

    OFCondition post(const somi::net::Address& url,
        const std::string& req_content_type,
        const std::string& req_body,
        std::function<void(unsigned int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader)
    {
        return post(url, {}, req_content_type, req_body, reader);
    }

    virtual OFCondition post(const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        const std::string& req_content_type,
        const std::string& req_body,
        std::function<void(unsigned int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader)
    {
        return req_set(Method::Post, url, headers, req_content_type, req_body, reader);
    }

    OFCondition put(const somi::net::Address& url,
        const std::string& req_content_type,
        const std::string& req_body,
        std::function<void(unsigned int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader)
    {
        return post(url, {}, req_content_type, req_body, reader);
    }

    virtual OFCondition put(const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        const std::string& req_content_type,
        const std::string& req_body,
        std::function<void(unsigned int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader)
    {
        return req_set(Method::Put, url, headers, req_content_type, req_body, reader);
    }

    OFCondition delete_(const somi::net::Address& url,
        std::function<void(unsigned int result_code, const std::string& content_type, std::string&& response_body)> reader)
    {
        return req_get(Method::Delete, url, {}, reader);
    }

    virtual OFCondition delete_(const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        std::function<void(unsigned int result_code, const std::string& content_type, std::string&& response_body)> reader)
    {
        return req_get(Method::Delete, url, headers, reader);
    }

    void getPeerStatistics(uint64_t& bytesReceived, uint64_t& bytesSent) const;

protected:
    std::unique_ptr<somi::net::Connection> m_con;

    enum class Method
    {
        Get,
        Put,
        Post,
        Delete
    };

    OFCondition req_get(Method method,
        const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        std::function<void(unsigned int result_code, const std::string& content_type, std::string&& response_body)> reader);

    OFCondition req_set(Method method,
        const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        const std::string& req_content_type,
        const std::string& req_body,
        std::function<void(unsigned int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader);

private:
    std::mutex m_mutex;
};

}
}
#endif  /// NSSOMI_HTTP_CLIENT_H