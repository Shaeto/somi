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
#include <somi/utils/utils.h>
#include <somi/net/sock/acceptor.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <thread>
#include <chrono>
#include <semaphore>
#include <functional>
#include <list>
#include <memory>
#include <ostream>
#include <string>

extern OFLogger testLogger;

NSTEST(SOCKET_ACCEPTOR)
{
    // тест проверки создания слушателя входящих запросов на случайных портах

    std::list<std::string> addresses = { "tcp://127.0.0.1:0", "tcp://[::1]:0", "tcp://*:0", "unix:/tmp/" + createGUID() };

    for (const auto& address : addresses)
    {
        // адрес на котором будет слушать тестовый приёмник подключений
        const somi::net::Address acceptor_address(address);
        // адрес на который привязался слушатель
        somi::net::Address assigned_address;
        // адрес на который поступил входящий запрос
        somi::net::Address socket_address;
        std::binary_semaphore started(0);

        class acceptor : public somi::net::SocketAcceptor
        {
        public:
            using somi::net::SocketAcceptor::SocketAcceptor;

        protected:
            OFCondition createConnection(const somi::net::Address& calling,
                const somi::net::Address& called,
                const somi::net::Address& socket_addr,
                DcmNativeSocketType sock,
                int transferTimeout,
                std::unique_ptr<somi::net::Connection>& con) const override final
            {
                // отказываемся создавать соединение, вызывающий сам позаботится о сокете
                con.reset();
                return EC_Normal;
            }
        };

        std::thread server(
            [&started, &acceptor_address, &assigned_address, &socket_address]()
            {
                OFLOG_INFO(testLogger, "acceptor starting for address " << acceptor_address.toString());

                acceptor acc(60, 60, 50);

                OFCondition cond = acc.accept(
                    acceptor_address,
                    [](unsigned long uptime) -> bool
                    {
                        OFLOG_INFO(testLogger, "disagree to continue accepting on uptime " << uptime);
                        return false;
                    },
                    [&started, &assigned_address](const somi::net::Address& listenAddr, const somi::net::Address& assignedAddr)
                    {
                        OFLOG_INFO(testLogger,
                            "acceptor started listening [ " << listenAddr.toString()
                                                            << "], assigned addr=" << assignedAddr.toString());
                        assigned_address = assignedAddr;
                        started.release();
                    },
                    [&socket_address](const somi::net::Address& calling,
                        const somi::net::Address& called,
                        std::unique_ptr<somi::net::Connection> con) -> bool
                    {
                        OFLOG_INFO(
                            testLogger, "accepted connection [" << calling.toString() << " -> " << called.toString() << "]");
                        socket_address = called;
                        return false;
                    });
                OFLOG_INFO(testLogger, "acceptor stopped, condition = " << cond.text());
            });
        NSCHECK(started.try_acquire_for(std::chrono::milliseconds(2000)));
        if (acceptor_address.scheme().typeof() == somi::net::Scheme::Type::tcp)
        {
            NSCHECK(assigned_address.port().defined());
        }
        else
        {
            NSCHECK(assigned_address.path().defined());
        }
        server.join();
    }

    return 0;
}
