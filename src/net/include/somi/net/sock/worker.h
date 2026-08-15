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

#ifndef NSSOMI_NETWORK_SOCKET_WORKERS_H
#define NSSOMI_NETWORK_SOCKET_WORKERS_H

#include <somi/net/acceptor.h>
#include <somi/parallel/worker.h>

#include <optional>
#include <unordered_map>
#include <list>
#include <set>

namespace somi
{

namespace net
{


class SocketAcceptWorker : public somi::parallel::worker
{
public:
    enum class acceptor_state
    {
        initializing,
        opened,
        starting,
        listening,
        finished,
        error
    };

    // структура описывающая текущее состояние работника
    struct State
    {
        // последнее известное состояние
        SocketAcceptWorker::acceptor_state state;
        // текстовый комментарий к состоянию, например описание ошибки
        std::string details;
    };

    // интерфейс слушателя событий изменения состояний работника
    // внимание! рекомендуется реализация очереди состояний и их обработка
    // в контексте исполнения не связанным с вызывающим методы интерфейса
    // для снижения вероятности крос-блокировок процессов
    class StateListener
    {
    public:
        virtual void onSocketAcceptWorkerState(
            somi::worker::worker_id_t id, const somi::net::Address& address, const State& state)
            = 0;

        virtual ~StateListener() {}
    };

public:
    SocketAcceptWorker(somi::worker::worker_id_t id, StateListener* state_listener);

    ~SocketAcceptWorker() override;

    OFCondition open(const somi::net::Address& address, int acceptTimeout, int transferTimeout, int backlog);

    const somi::net::Address& acceptorAddress() const
    {
        return m_acceptor_address;
    }

    somi::net::Address acceptorAssignedAddress() const
    {
        std::unique_lock lock(m_acceptor_mutex);
        return m_acceptor_assigned_address;
    }

    acceptor_state acceptorState() const
    {
        return m_acceptor_state.load(std::memory_order_relaxed);
    }

    void transferTimeout(int transferTimeout);

protected:
    mutable std::mutex m_acceptor_mutex;
    std::unique_ptr<somi::net::Acceptor> m_acceptor;
    OFCondition m_acceptor_condition;
    somi::net::Address m_acceptor_address;
    somi::net::Address m_acceptor_assigned_address;
    std::atomic<acceptor_state> m_acceptor_state;

    void run() override;

    virtual void onListenStart([[maybe_unused]] const somi::net::Address& listen_address, [[maybe_unused]] const somi::net::Address& assigned_address) const
    {
    }

    virtual void onListenStop([[maybe_unused]] const somi::net::Address& listen_address) const {};

    virtual void onConnection([[maybe_unused]] const somi::net::Address& calling,
        [[maybe_unused]] const somi::net::Address& called,
        [[maybe_unused]] std::unique_ptr<somi::net::Connection> con) const {};

    virtual OFCondition createNetworkAcceptor(
        int acceptTimeout, int transferTimeout, int backlog, std::unique_ptr<somi::net::Acceptor>& acceptor) const;

    OFCondition condition() const
    {
        std::unique_lock l(m_acceptor_mutex);
        return m_acceptor_condition;
    }

    void condition(const OFCondition& cond)
    {
        std::unique_lock l(m_acceptor_mutex);
        m_acceptor_condition = cond;
    }

    void acceptorState(acceptor_state state)
    {
        m_acceptor_state.store(state, std::memory_order_relaxed);
        if (m_state_listener != nullptr)
            m_state_listener->onSocketAcceptWorkerState(getWorkerID(), m_acceptor_address, { state, "" });
    }

    void acceptorState(const OFCondition& cond, acceptor_state state)
    {
        {
            std::unique_lock l(m_acceptor_mutex);
            m_acceptor_condition = cond;
        }
        m_acceptor_state.store(state, std::memory_order_relaxed);
        if (m_state_listener != nullptr)
            m_state_listener->onSocketAcceptWorkerState(getWorkerID(), m_acceptor_address, { state, cond.text() });
    }

private:
    StateListener* m_state_listener;
};

class SocketAcceptManager : public somi::parallel::activemanager, public SocketAcceptWorker::StateListener
{
public:
    SocketAcceptManager(
        unsigned int max_workers, unsigned int wait_time_ms, int acceptTimeout, int transferTimeout, int backlog);

    ~SocketAcceptManager() override;

    virtual OFCondition acceptorAdd(const std::string& handler_uid, const somi::net::Address& address, int transferTimeout);

    OFCondition acceptorRemove(const std::string& handler_uid);

    OFCondition acceptorState(
        const std::string& handler_uid, SocketAcceptWorker::acceptor_state& state, somi::net::Address& assigned_address) const;

    bool acceptorExists(const std::string& handler_uid) const;

protected:
    void manage() override final;

    virtual OFCondition createAcceptWorker(somi::worker::worker_id_t id,
        const somi::net::Address& address,
        int acceptTimeout,
        int transferTimeout,
        int backlog,
        std::unique_ptr<somi::worker>& accept_worker);

    void onSocketAcceptWorkerState(
        somi::worker::worker_id_t id, const somi::net::Address& address, const SocketAcceptWorker::State& state) override;

    virtual void onAcceptorState(const std::string& handler_uid, const SocketAcceptWorker::State& state) const;

private:
    // структура описывающая параметры и состояние сервиса
    struct _AcceptorHandlerParameters
    {
        // заказанный для приёма входящих запросов адрес
        somi::net::Address address;
        // рекомендованное значение таймаута при передачи данных
        int transferTimeout;
        // идентификатор работника обеспечивающего приём запросов
        std::optional<somi::worker::worker_id_t> worker_id;
    };
    // карта идентификаторов обработчиков запросов и соответствующих им сетевых адресов
    std::unordered_map<std::string, _AcceptorHandlerParameters> m_handlers;

    // структура описывающая состояние приёмника
    struct _AcceptorState
    {
        // список идентификаторов обработчиков на основе которых создан приёмник
        std::set<std::string> uids;
        // рекомендованное значение таймаута как минимум таймаутов от всех связанных сервисов
        int transferTimeout;
        // идентификатор работника обеспечивающего приём запросов
        std::optional<somi::worker::worker_id_t> worker_id;
    };
    // карта адресов требуемых приёмников и их состояние
    std::unordered_map<somi::net::Address, _AcceptorState> m_acceptors;

    // карта последних известных состояний приёмников полученых от них
    std::unordered_map<somi::net::Address, SocketAcceptWorker::State> m_acceptors_state;
    // блокировка для карты последних известных состояний приёмников
    std::mutex m_acceptors_state_mutex;

    void findAcceptWorker(const std::string& handler_uid, std::function<void(SocketAcceptWorker&)> reader);

    void findAcceptWorker(const somi::net::Address& address, std::function<void(SocketAcceptWorker&)> reader);

    void findAcceptWorker(const std::string& handler_uid, std::function<void(const SocketAcceptWorker&)> reader) const;

    void findAcceptWorker(const somi::net::Address& address, std::function<void(const SocketAcceptWorker&)> reader) const;

    // обработка списка m_handlers для получения адресов приёмников в m_acceptors
    // вызывается при любом изменении состояния m_handlers
    void normalizeAcceptors();

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t id) override final;

    void onWorkFinish(const somi::worker& w) override;

private:
    int m_acceptTimeout;
    int m_transferTimeout;
    int m_backlog;
};

}
}
#endif  /// NSSOMI_NETWORK_SOCKET_WORKERS_H