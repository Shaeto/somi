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
    OFCondition open(const somi::net::Address& calledAddress, int connectTimeout, int transferTimeout);

    // создание подключения к HTTP сервису используя TLS
    OFCondition open(const somi::net::Address& calledAddress,
        somi::net::TLSConnectionProfile& profile,
        int connectTimeout,
        int transferTimeout);

    void close();

    OFCondition get(const somi::net::Address& url,
        std::function<void(int result_code, const std::string& content_type, std::string&& response_body)> reader)
    {
        return get(url, {}, reader);
    }

    virtual OFCondition get(const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        std::function<void(int result_code, const std::string& content_type, std::string&& response_body)> reader)
    {
        return req_get(Method::Get, url, headers, reader);
    }

    OFCondition post(const somi::net::Address& url,
        const std::string& req_content_type,
        const std::string& req_body,
        std::function<void(int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader)
    {
        return post(url, {}, req_content_type, req_body, reader);
    }

    virtual OFCondition post(const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        const std::string& req_content_type,
        const std::string& req_body,
        std::function<void(int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader)
    {
        return req_set(Method::Post, url, headers, req_content_type, req_body, reader);
    }

    OFCondition put(const somi::net::Address& url,
        const std::string& req_content_type,
        const std::string& req_body,
        std::function<void(int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader)
    {
        return post(url, {}, req_content_type, req_body, reader);
    }

    virtual OFCondition put(const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        const std::string& req_content_type,
        const std::string& req_body,
        std::function<void(int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader)
    {
        return req_set(Method::Put, url, headers, req_content_type, req_body, reader);
    }

    OFCondition delete_(const somi::net::Address& url,
        std::function<void(int result_code, const std::string& content_type, std::string&& response_body)> reader)
    {
        return req_get(Method::Delete, url, {}, reader);
    }

    virtual OFCondition delete_(const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        std::function<void(int result_code, const std::string& content_type, std::string&& response_body)> reader)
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
        std::function<void(int result_code, const std::string& content_type, std::string&& response_body)> reader);

    OFCondition req_set(Method method,
        const somi::net::Address& url,
        const std::vector<std::pair<std::string, std::string>>& headers,
        const std::string& req_content_type,
        const std::string& req_body,
        std::function<void(int result_code, const std::string& resp_content_type, std::string&& resp_body)> reader);

private:
    std::mutex m_mutex;
};

}
}
#endif  /// NSSOMI_HTTP_CLIENT_H