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

#include <somi/vendor.h>
#include <somi/config2.h>
#include <somi/net.h>
#include <somi/http/client.h>
#include <somi/utils/sysutils.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/net/address.h>
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#ifndef _MSC_VER
#include <signal.h>
#endif

int main()
{
    int app_result = 0;

    unsigned int timeout_connect = 60;
    unsigned int timeout_transfer = 60;

#ifndef _MSC_VER
    ::signal(SIGPIPE, SIG_IGN);
#endif

    somi::net::init();

    std::string somi_base_url
        = std::string{ "unix://%2Fvar%2Frun%2F" } + VENDOR_SPECIFIC_PATH + "%2F" + std::string{ somi::config::webapi_uds_file };
    somi::net::Address somi_addr(somi_base_url);

    somi::http::Client cli;
    OFCondition cond = cli.open(somi_addr, timeout_connect, timeout_transfer);
    if (cond.bad())
    {
        std::cerr << "Failed to connect " << somi_base_url << ": " << cond.text() << std::endl;
        return -1;
    }

    std::vector<std::pair<std::string, std::string>> headers;
    if (somi_addr.scheme().typeof() == somi::net::Scheme::Type::unix)
    {
        std::string user_name;
        std::string client_id;
        std::string client_addr;
        std::string scopes;

        // для общения внутри UNIX домена используем доверительные отношения с сервисом
        // это позволяет миновать этап авторизации
        headers.emplace_back("X-NSSOMI-Trusted", "1");

        // используем имя системного пользователя как имя авторизуемого
        if (!somi::sysutil::username(user_name))
        {
            user_name = "admin";
        }
        client_id = "system";
        headers.emplace_back("Authorization", "Digest username=\"" + user_name + "\", client_id=\"" + client_id + "\"");

        // используем имя терминального устройства как адрес авторизуемого
        if (!somi::sysutil::ttyname(client_addr))
        {
            client_addr = "unknown";
        }
        headers.emplace_back("X-Forwarded-For", client_addr);

        // запрашиваемые области интереса и уровень доступа
        scopes = "somi.read";
        headers.emplace_back("X-NSSOMI-Scopes", scopes);
    }
    else {}

    std::string service_url = somi_base_url + "/api/properties/automationTable";
    cond = cli.get(somi::net::Address(service_url),
        headers,
        [](int result_code, const std::string& content_type, std::string&& response_body)
        {
            std::cout << "Status = " << result_code << std::endl;
            std::cout << "Content type = " << content_type << std::endl;
            std::cout << "Response body = " << response_body << std::endl;
        });

#if 0
    {
        uint64_t recv, sent;
        cli.getPeerStatistics(recv, sent);
        std::cerr << "Peer statistics " << recv << ", " << sent << std::endl;
    }
#endif

    if (cond.bad())
    {
        std::cerr << "Failed to send GET request to " << service_url << ": " << cond.text() << std::endl;
        return -1;
    }

    return app_result;
}
