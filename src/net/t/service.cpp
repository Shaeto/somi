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
#include <somi/net/sock/acceptor.h>
#include <somi/net/sock/connector.h>
#include <somi/net/sock/worker.h>
#include <somi/net/tcp/layer.h>
#include <somi/net/stream.h>
#include <dcmtk/oflog/oflog.h>
#include <somi/crypto/crchash.h>  // CRC SUM
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/net/tcp/connection.h>
#include <somi/parallel/worker.h>
#include <random>
#include <thread>
#include <chrono>
#include <map>
#include <algorithm>
#include <cstddef>
#include <functional>
#include <istream>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

extern OFLogger testLogger;

/** тест на основе полноценного сервиса приёма и обработки входящих сетевых запросов
 * клиент и сервис используют многогозадачность
 * для прохождения теста все сценарии должны завершиться успешно
 */

// количество тестовых задач для исполнения в рамках данного теста
static const unsigned int num_test_tasks = 1000;

// количество одновременно работающих тестовых клиентов
static const unsigned int num_parallel_clients = 30;

// количество одновременно работающих обработчиков тестовых заданий
static const unsigned int num_parallel_handlers = 10;

// исполнитель тестового задания полученного от клиента
class TestServiceRequestHandler : public somi::parallel::worker
{
public:
    TestServiceRequestHandler(uint64_t id, std::unique_ptr<somi::net::Connection> con)
    : somi::parallel::worker(id)
    , m_con(std::move(con))
    {
    }

private:
    std::unique_ptr<somi::net::Connection> m_con;

    void run() override final
    {
        if (!m_con)
            return;

        // прописываем соединению функцию определения экстренного завершения работы
        m_con->onContinue(
            [this]([[maybe_unused]] const somi::net::Connection& con, [[maybe_unused]] unsigned long uptime) -> bool
            {
                return !cancelled();
            });

        // отдаём соединение потоковому классу, это делать не обязательно
        // является дополнительным уровнем тестирования
        somi::net::iostream io(std::move(m_con));


        // реализация тестового протокола
        // 1. читаем количество входных символов
        // 2. читаем указанное количество символов из потока
        // 3. вычисляем контрольную сумму данных
        // 4. посылаем контрольную сумму клиенту сервиса
        uint32_t user_length;
        try
        {
            io.read(reinterpret_cast<char*>(&user_length), sizeof user_length);
        }
        catch (const std::ios_base::failure& e)
        {
            OFLOG_INFO(testLogger, "Server Error: Invalid input. Not an integer: " << e.code() << ", " << e.what());
            return;
        }

        if (user_length == 0 || user_length >= 65536)
        {
            OFLOG_INFO(testLogger, "Server Error: Invalid packet length " << user_length);
            return;
        }

        std::vector<std::byte> buffer(user_length);
        try
        {
            io.read(reinterpret_cast<char*>(buffer.data()), static_cast<ssize_t>(buffer.size()));
            if (io.gcount() != user_length)
            {
                OFLOG_INFO(testLogger, "Server Error: Invalid number of packet bytes " << io.gcount());
                return;
            }
        }
        catch (const std::ios_base::failure& e)
        {
            OFLOG_INFO(testLogger, "Server Error: Packet read error: " << e.code() << ", " << e.what());
            return;
        }

        uint32_t csum = CRC32Hash::Evaluate(buffer.data(), buffer.size());
        try
        {
            io.write(reinterpret_cast<const char*>(&csum), sizeof csum);
            io.flush();
        }
        catch (const std::ios_base::failure& e)
        {
            OFLOG_INFO(testLogger, "Server Error: Packet CRC write error: " << e.code() << ", " << e.what());
            return;
        }
        OFLOG_DEBUG(testLogger, "Server: received packet size " << buffer.size() << " crc32 " << std::hex << csum);
    }
};

// менеджер задач обработки поступивших запросов
class TestServiceRequestManager : public somi::parallel::activemanager
{
public:
    using somi::parallel::activemanager::activemanager;

    void add_request(std::unique_ptr<somi::net::Connection> con)
    {
        std::unique_lock locker(m_task_mutex);
        m_tasks.emplace_back(std::move(con));
    }

    size_t queue_size()
    {
        std::unique_lock locker(m_task_mutex);
        return m_tasks.size();
    }

private:
    std::mutex m_task_mutex;
    std::list<std::unique_ptr<somi::net::Connection>> m_tasks;

    std::unique_ptr<somi::worker> makeNextWorker(uint64_t id) override final
    {
        std::unique_lock locker(m_task_mutex);

        if (m_tasks.empty())
            return nullptr;

        auto w = std::make_unique<TestServiceRequestHandler>(id, std::move(m_tasks.front()));
        m_tasks.pop_front();
        return w;
    }
};

// класс превращения принятого ранее входящего запроса в соединение
class TestSocketAcceptor : public somi::net::SocketAcceptor
{
public:
    using somi::net::SocketAcceptor::SocketAcceptor;

protected:
    OFCondition createConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        const somi::net::Address& socket_addr,
        DcmNativeSocketType sock,
        unsigned int transferTimeout,
        std::unique_ptr<somi::net::Connection>& con) const override final
    {
        // важнейший метод: создаем экземпляр класса передачи данных по сокету и информации об адресе

        OFLOG_DEBUG(testLogger,
            "create server connection for socket [" << calling.toString() << " -> " << called.toString() << ", "
                                                    << socket_addr.toString() << "]");

        std::shared_ptr<somi::net::LayerTCP> layer = std::make_shared<somi::net::LayerTCP>();
        if (layer == nullptr)
            return EC_MemoryExhausted;
        std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, false));
        if (tcon == nullptr)
            return EC_IllegalParameter;
        con = std::make_unique<somi::net::ConnectionTCP>(transferTimeout, layer, std::move(tcon));
        if (con == nullptr)
            return EC_MemoryExhausted;
        OFCondition cond = con->serverSideHandshake();
        if (cond.bad())
            return cond;
        return EC_Normal;
    }
};

// тестовый работник обеспечивающий приём сетевого подключения
class TestSocketRequestReceiver : public somi::net::SocketAcceptWorker
{
public:
    TestSocketRequestReceiver(uint64_t id, TestServiceRequestManager* req_man)
    : somi::net::SocketAcceptWorker(id, nullptr)
    , m_req_man(req_man)
    {
    }

protected:
    // реализуем метод создания работником экземпляра класса приёма запросов
    OFCondition createNetworkAcceptor(unsigned int acceptTimeout,
        unsigned int transferTimeout,
        unsigned int backlog,
        std::unique_ptr<somi::net::Acceptor>& acceptor) const override final
    {
        acceptor = std::make_unique<TestSocketAcceptor>(acceptTimeout, transferTimeout, backlog);
        return EC_Normal;
    }

    // наследуем событийные методы, будем печатать уведомления

    void onListenStart(
        const somi::net::Address& listen_address, const somi::net::Address& assigned_address) const override final
    {
        OFLOG_DEBUG(testLogger,
            "accept worker [" << getWorkerID() << ", " << listen_address.toString() << "] start listening on ["
                              << assigned_address.toString() << "]");
    }

    void onListenStop(const somi::net::Address& listen_address) const override final
    {
        OFLOG_DEBUG(testLogger,
            "accept worker [" << getWorkerID() << ", " << listen_address.toString() << "] stop listening, "
                              << condition().text());
    }

    void onConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        std::unique_ptr<somi::net::Connection> con) const override final
    {
        // в этот момент входящий запрос обработан, связь установлена, канал передачи данных доступен для использования
        OFLOG_DEBUG(testLogger,
            "accept worker [" << getWorkerID() << "] received incoming request " << calling.toString() << " -> "
                              << called.toString());

        // пора отдать канал связи исполнителю сервиса
        if (m_req_man)
            m_req_man->add_request(std::move(con));
    }

private:
    TestServiceRequestManager* m_req_man;
};

// тестовый менеджер подключений к сервису
class TestSocketAcceptManager02 : public somi::net::SocketAcceptManager
{
public:
    TestSocketAcceptManager02(unsigned int max_workers,
        unsigned int wait_time_ms,
        unsigned int acceptTimeout,
        unsigned int transferTimeout,
        unsigned int backlog,
        TestServiceRequestManager* req_man)
    : somi::net::SocketAcceptManager(max_workers, wait_time_ms, acceptTimeout, transferTimeout, backlog)
    , m_req_man(req_man)
    {
    }

private:
    TestServiceRequestManager* m_req_man;

    OFCondition createAcceptWorker(uint64_t id,
        const somi::net::Address& address,
        unsigned int acceptTimeout,
        unsigned int transferTimeout,
        unsigned int backlog,
        std::unique_ptr<somi::worker>& accept_worker) override final
    {
        auto ptr = std::make_unique<TestSocketRequestReceiver>(id, m_req_man);
        if (ptr.get() == nullptr)
            return EC_MemoryExhausted;

        OFCondition cond = ptr->open(address, acceptTimeout, transferTimeout, backlog);

        if (cond.bad())
            return cond;

        accept_worker = std::move(ptr);

        return EC_Normal;
    }
};

// класс создания запроса и превращения успешного сетевого запроса в соединение с удалённым сервисом
class TestClientConnector : public somi::net::SocketConnector
{
public:
    using somi::net::SocketConnector::SocketConnector;

private:
    OFCondition createConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        DcmNativeSocketType sock,
        unsigned int transferTimeout,
        std::unique_ptr<somi::net::Connection>& con) const override final
    {
        OFLOG_DEBUG(
            testLogger, "create client connection for socket [" << calling.toString() << " -> " << called.toString() << "]");

        std::shared_ptr<somi::net::LayerTCP> layer = std::make_shared<somi::net::LayerTCP>();
        if (layer == nullptr)
            return EC_MemoryExhausted;
        std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, false));
        if (tcon == nullptr)
            return EC_IllegalParameter;
        OFCondition cond = tcon->clientSideHandshake();
        if (cond.bad())
            return cond;
        con = std::make_unique<somi::net::ConnectionTCP>(transferTimeout, layer, std::move(tcon));
        if (con == nullptr)
            return EC_MemoryExhausted;
        return EC_Normal;
    }
};

// тестовый клиент обращения к удалённому сервису и порождения для него задачи
class TestClientWorker : public somi::parallel::worker
{
public:
    TestClientWorker(uint64_t id, const somi::net::Address& address) : somi::parallel::worker(id), m_service_address(address)
    {
    }

    const somi::net::Address& serviceAddress() const
    {
        return m_service_address;
    }

    OFCondition condition() const
    {
        std::unique_lock l(m_client_mutex);
        return m_client_condition;
    }

    void condition(OFCondition cond)
    {
        std::unique_lock l(m_client_mutex);
        m_client_condition = cond;
    }

private:
    mutable std::mutex m_client_mutex;
    OFCondition m_client_condition;
    somi::net::Address m_service_address;

    void run() override final
    {
        TestClientConnector connector(5, 5);
        std::unique_ptr<somi::net::Connection> con;

        OFCondition cond = connector.connect(somi::net::Address(), m_service_address, nullptr, con);
        if (cond.bad())
        {
            condition(cond);
            OFLOG_INFO(testLogger, "Client Error: Failed to connect " << m_service_address.toString() << ", " << cond.text());
            return;
        }

        // отдаём соединение потоковому классу
        somi::net::iostream io(std::move(con));

        // генерируем тестовую фразу
        std::random_device rd;
        std::mt19937 engine(rd());
        std::uniform_int_distribution<unsigned int> dist(0, 255);

        const uint32_t size = std::uniform_int_distribution<uint32_t>(1, 65535)(engine);
        std::vector<std::byte> data(size);

        std::generate(data.begin(),
            data.end(),
            [&]()
            {
                return static_cast<std::byte>(dist(engine));
            });

        uint32_t data_csum = CRC32Hash::Evaluate(data.data(), data.size());
        try
        {
            io.write(reinterpret_cast<const char*>(&size), sizeof size);
            io.flush();
        }
        catch (const std::ios_base::failure& e)
        {
            OFLOG_INFO(testLogger, "Client Error: Can not write packet length: " << e.code() << ", " << e.what());
            condition(EC_InvalidStream);
            return;
        }
        try
        {
            io.write(reinterpret_cast<const char*>(data.data()), static_cast<ssize_t>(data.size()));
            io.flush();
        }
        catch (const std::ios_base::failure& e)
        {
            OFLOG_INFO(testLogger, "Client Error: Can not write packet: " << e.code() << ", " << e.what());
            condition(EC_InvalidStream);
            return;
        }

        OFLOG_DEBUG(testLogger, "Client: sent packet size " << size << " crc32 " << std::hex << data_csum);

        uint32_t csum = 0;
        try
        {
            io.read(reinterpret_cast<char*>(&csum), sizeof csum);
        }
        catch (const std::ios_base::failure& e)
        {
            OFLOG_INFO(testLogger, "Client Error: Invalid input. Not an integer: " << e.code() << ", " << e.what());
            condition(EC_InvalidStream);
            return;
        }

        if (csum != data_csum)
        {
            OFLOG_INFO(
                testLogger, "Client: server sent wrong checksum " << std::hex << csum << " (must be " << data_csum << ")");
            condition(EC_InvalidValue);
            return;
        }
    }
};

// менеджер задач на основе тестовых клиентов
class TestClientManager : public somi::parallel::activemanager
{
public:
    TestClientManager(unsigned int max_workers, unsigned int wait_time_ms)
    : somi::parallel::activemanager(max_workers, wait_time_ms)
    {
        m_num_bad = m_num_good = 0;
    }

    void add_test_task(somi::net::Address address)
    {
        auto lock = acquireManagerWriteLock();
        m_tasks.emplace_back(address);
    }

    size_t test_queue_size() const
    {
        auto lock = acquireManagerReadLock();
        return m_tasks.size();
    }

    size_t num_good_tests() const
    {
        auto lock = acquireManagerReadLock();
        return m_num_good;
    }

    size_t num_bad_tests() const
    {
        auto lock = acquireManagerReadLock();
        return m_num_bad;
    }

    std::map<std::string, std::pair<unsigned int, unsigned int>> statistics() const
    {
        auto lock = acquireManagerReadLock();
        return m_failed_tasks_stat;
    }

protected:
    void onWorkFinish(const somi::worker& w) override final
    {
        const TestClientWorker& tester = static_cast<const TestClientWorker&>(w);

        std::string stat_key = tester.serviceAddress().toString();
        auto it = m_failed_tasks_stat.find(stat_key);
        if (it == m_failed_tasks_stat.end())
        {
            it = m_failed_tasks_stat.emplace(stat_key, std::make_pair(0, 0)).first;
        }

        if (tester.condition().good())
        {
            m_num_good++;
            it->second.first++;
        }
        else
        {
            m_num_bad++;
            it->second.second++;
        }
    }

private:
    std::list<somi::net::Address> m_tasks;
    std::map<std::string, std::pair<unsigned int, unsigned int>> m_failed_tasks_stat;
    size_t m_num_good, m_num_bad;

    std::unique_ptr<somi::worker> makeNextWorker(uint64_t id) override final
    {
        if (m_tasks.empty())
            return nullptr;

        auto task_url = m_tasks.front();
        m_tasks.pop_front();

        return std::make_unique<TestClientWorker>(id, task_url);
    }
};

NSTEST(SOCKET_SERVICE)
{
    struct test_service_definition
    {
        test_service_definition(std::string uid_, std::string addr1, std::string addr2)
        : uid(uid_)
        , bind_addr(addr1)
        , call_addr(addr2)
        , num_tests(0)
        {
        }

        std::string uid;
        somi::net::Address bind_addr;
        somi::net::Address call_addr;

        unsigned int num_tests;
    };

#if 1
    std::vector<test_service_definition> services = { test_service_definition("t1_1", "tcp://127.0.0.1:0", ""),
        test_service_definition("t1_2", "tcp://[::1]:0", ""),
        test_service_definition("t1_3", "tcp://*:0", "tcp://localhost:0"),
        test_service_definition("t1_4", "unix://%2Ftmp%2F" + createGUID(), "") };
#else
    std::vector<test_service_definition> services = { test_service_definition("4", "unix://%2Ftmp%2F" + createGUID(), "") };
#endif

    // 100 параллельных обработчиков запросов максимум, цикл проверки команд и состояний 10 мс
    TestServiceRequestManager srm(num_parallel_handlers, 10);

    // количество приёмников ставим по описанию, цикл проверки команд и состояний 10 мс
    TestSocketAcceptManager02 sam(static_cast<unsigned int>(services.size()) + 1, 10, 5, 5, 50, &srm);

    // запускаем менеджер обработчиков запросов
    srm.start();

    // запускаем менеджер приемников запросов от тестовых клиентов
    sam.start();

    // регистрируем приёмники по указанным адресам
    for (const auto& srv : services)
    {
        sam.acceptorAdd(srv.uid, srv.bind_addr, 5);
    }

    unsigned int num_listening = 0;
    {
        // дожидаемся достижения приёмниками рабочего состояния и узнаём номера портов (мы используем динамические для теста)
        std::this_thread::sleep_for(std::chrono::milliseconds(2000));

        for (auto& srv : services)
        {
            somi::net::SocketAcceptWorker::acceptor_state state;
            somi::net::Address assigned_address;

            if (sam.acceptorState(srv.uid, state, assigned_address).good()
                && state == somi::net::SocketAcceptWorker::acceptor_state::listening)
            {
                num_listening++;
                somi::net::Address srv_addr = srv.call_addr.defined() ? srv.call_addr : srv.bind_addr;
                // актуализируем присвоенный номер порта
                if (assigned_address.port().defined())
                    srv_addr.port(assigned_address.port().tcp_port());
                srv.call_addr = srv_addr;
            }
        }

        if (num_listening == services.size())
        {
            // количество запустившихся приёмников соответствует условиям теста
            // подготавливаем клиентов тестового сервиса

            std::string test_handler_addresses_info;
            for (const auto& a : services)
            {
                if (test_handler_addresses_info.length())
                    test_handler_addresses_info += ", ";
                test_handler_addresses_info += a.call_addr.toString();
            }

            OFLOG_INFO(testLogger,
                "Started " << num_listening << " service request receivers at [" << test_handler_addresses_info << "]");

            // длина цикла проверки состояния клиентов 10 мс
            const unsigned int check_client_queue_ms = 10;

            TestClientManager tcm(num_parallel_clients, check_client_queue_ms);

            // запускаем менеджер тестовых клиентов
            tcm.start();

            // ну что, поехали ?

            OFLOG_INFO(testLogger, "Generating " << num_test_tasks << " service tasks");

            for (unsigned int i = 0; i < num_test_tasks; i++)
            {
                size_t index = i % services.size();
                auto& s = services[index];
                s.num_tests++;
                tcm.add_test_task(s.call_addr);
            }

            // параметры ожидания исполнения тестовых запросов
            int test_time_ms = 10000;
            int test_cond_check_ms = 5;
            int test_check_tries = test_time_ms / test_cond_check_ms;

            for (int j = 0; j < test_check_tries; j++)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(test_cond_check_ms));
                if (tcm.test_queue_size() == 0 && tcm.numOfWorkers() == 0)
                    break;
            }

            OFLOG_INFO(testLogger, "Stopping test client manager");

            // останавливаем тестовых клиентов
            tcm.cancel();
            tcm.join();

            OFLOG_INFO(testLogger, "Num good tests = " << tcm.num_good_tests());
            OFLOG_INFO(testLogger, "Num failed tests = " << tcm.num_bad_tests());

            auto stats = tcm.statistics();
            for (const auto& [key, value] : stats)
            {
                OFLOG_INFO(testLogger, key << " = [" << value.first << " good, " << value.second << " failed]");
            }
        }
    }

    // останавливаем приёмники
    OFLOG_INFO(testLogger, "Stopping test service acceptors manager");
    sam.cancel();
    sam.join();

    // останавливаем обработчики
    OFLOG_INFO(testLogger, "Stopping test service handler manager");
    srm.cancel();
    srm.join();

    NSCHECK(num_listening == services.size());
    NSCHECK(sam.numActiveWorkers() == 0);

    sam.freeAllWorkers();
    NSCHECK(sam.numOfWorkers() == 0);

    return 0;
}
