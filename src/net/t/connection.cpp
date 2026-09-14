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

#include <somi/tests/test.h>
#include <somi/net/sock/connector.h>
#include <somi/net/stream.h>

#include <thread>
#include <chrono>

#include <dcmtk/oflog/oflog.h>

extern OFLogger testLogger;

NSTEST(CONNECTION)
{
    somi::net::SocketTCPConnector stc(10);
    std::unique_ptr<somi::net::Connection> con;

    std::string service_address = "http://www.google.com";
    //    std::string service_address = "unix://%2Fvar%2Frun%2Fsomi%2Fwebapi.sock";

    OFCondition cond = stc.connect(somi::net::Address(), somi::net::Address(service_address), 5, nullptr, con);
    if (cond.good())
    {
        // отдаём соединение потоковому классу
        somi::net::iostream io(std::move(con));

        io << "GET / HTTP/1.0" << std::endl << std::endl;
        io.flush();

        std::string line;

        while (std::getline(io, line))
        {
            OFLOG_INFO(testLogger, line);
        }
    }
    else
        OFLOG_INFO(testLogger, "Connect Error: " << cond.text());

    return 0;
}
