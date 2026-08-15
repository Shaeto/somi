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
