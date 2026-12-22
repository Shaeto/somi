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
#include <somi/utils/utils.h>
#include <somi/net/sock/worker.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <thread>
#include <chrono>
#include <list>
#include <memory>
#include <ostream>
#include <string>
#include <utility>

extern OFLogger testLogger;

// тест классов somi::net::SocketAcceptManager и somi::net::SocketAcceptWorker
// обеспечивающих создание сервиса принимающего запросы на 1..N сетевых адресах
// в данном случае тестируется возможность открывать группу соединений на адресах
// разного типа

// тестовый работник обеспечивающий приём сетевых подключений
class TestSocketAcceptWorker : public somi::net::SocketAcceptWorker
{
public:
    // наследуем конструкторы
    using somi::net::SocketAcceptWorker::SocketAcceptWorker;

protected:
    // наследуем событийные методы

    void onListenStart(
        const somi::net::Address& listen_address, const somi::net::Address& assigned_address) const override final
    {
        OFLOG_INFO(testLogger,
            "accept worker [" << getWorkerID() << ", " << listen_address.toString() << "] start listening on ["
                              << assigned_address.toString() << "]");
    }

    void onListenStop(const somi::net::Address& listen_address) const override final
    {
        OFLOG_INFO(testLogger, "accept worker [" << getWorkerID() << ", " << listen_address.toString() << "] stop listening");
    }

    void onConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        std::unique_ptr<somi::net::Connection> con) const override final
    {
        OFLOG_INFO(testLogger,
            "accept worker [" << getWorkerID() << "] received request " << calling.toString() << " -> " << called.toString());
        con.reset();
    }
};

// тестовый менеджер подключений к сервису
class TestSocketAcceptManager01 : public somi::net::SocketAcceptManager
{
public:
    // 100 приёмников, цикл проверки команд и состояний 100 мс
    TestSocketAcceptManager01() : somi::net::SocketAcceptManager(100, 100, 60, 60, 50)
    {
    }

private:
    OFCondition createAcceptWorker(uint64_t id,
        const somi::net::Address& address,
        unsigned int acceptTimeout,
        unsigned int transferTimeout,
        unsigned int backlog,
        std::unique_ptr<somi::worker>& accept_worker) override final
    {
        auto ptr = std::make_unique<TestSocketAcceptWorker>(id, nullptr);
        if (ptr.get() == nullptr)
            return EC_MemoryExhausted;

        OFCondition cond = ptr->open(address, acceptTimeout, transferTimeout, backlog);

        if (cond.bad())
            return cond;

        accept_worker = std::move(ptr);

        return EC_Normal;
    }
};

NSTEST(SOCKET_ACCEPT_MANAGER_2)
{
    std::list<std::pair<std::string, std::string>> services = {
        { "1", "tcp://127.0.0.1:0" }, { "2", "tcp://[::1]:0" }, { "3", "tcp://*:0" }, { "4", "unix://%2Ftmp%2F" + createGUID() }
    };

    TestSocketAcceptManager01 sam;
    sam.start();

    for (const auto& srv : services)
    {
        NSDIAG(srv.first << ", " << srv.second);
        NSCHECK(sam.acceptorAdd(srv.first, somi::net::Address(srv.second), 5).good());
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(2000));

    // 127.0.0.1:0 и [::1]:0 поглощены *:0
    NSCHECK(sam.numOfWorkers() == 2);

    size_t num_listening = 0;

    for (const auto& srv : services)
    {
        somi::net::SocketAcceptWorker::acceptor_state state;
        somi::net::Address aa;
        OFCondition cond = sam.acceptorState(srv.first, state, aa);
        if (cond.good() && state == somi::net::SocketAcceptWorker::acceptor_state::listening)
        {
            num_listening++;
        }
        else
            NSDIAG("can not get acceptor " << srv.first << " state: " << cond.text());
    }

    sam.cancel();
    sam.join();

    // 127.0.0.1:0 и [::1]:0 поглощены *:0
    NSCHECK(num_listening == services.size());
    NSCHECK(sam.numActiveWorkers() == 0);

    sam.freeAllWorkers();
    NSCHECK(sam.numOfWorkers() == 0);

    OFLOG_INFO(testLogger, "ACCEPTMAN test done");

    return 0;
}

NSTEST(SOCKET_ACCEPT_MANAGER_3)
{
    std::list<std::pair<std::string, std::string>> services
        = { { "1", "tcp://127.0.0.1:0" }, { "2", "tcp://[::1]:0" }, { "4", "unix://%2Ftmp%2F" + createGUID() } };

    TestSocketAcceptManager01 sam;
    sam.start();

    for (const auto& srv : services)
    {
        NSDIAG(srv.first << ", " << srv.second);
        NSCHECK(sam.acceptorAdd(srv.first, somi::net::Address(srv.second), 5).good());
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(2000));

    NSCHECK(sam.numOfWorkers() == 3);

    size_t num_listening = 0;

    for (const auto& srv : services)
    {
        somi::net::SocketAcceptWorker::acceptor_state state;
        somi::net::Address aa;
        OFCondition cond = sam.acceptorState(srv.first, state, aa);
        if (cond.good() && state == somi::net::SocketAcceptWorker::acceptor_state::listening)
        {
            num_listening++;
        }
        else
            NSDIAG(cond.text());
    }

    sam.cancel();
    sam.join();

    NSCHECK(num_listening == services.size());
    NSCHECK(sam.numActiveWorkers() == 0);

    sam.freeAllWorkers();
    NSCHECK(sam.numOfWorkers() == 0);

    OFLOG_INFO(testLogger, "ACCEPTMAN test done");

    return 0;
}
