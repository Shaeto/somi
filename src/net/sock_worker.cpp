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

#include <somi/net/sock/worker.h>
#include <somi/net/sock/acceptor.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/net/acceptor.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/parallel/worker.h>
#include <somi/worker.h>
#include <algorithm>
#include <compare>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>

namespace somi
{

namespace net
{

SocketAcceptWorker::SocketAcceptWorker(uint64_t id, StateListener* state_listener)
: somi::parallel::worker(id)
, m_acceptor_state(acceptor_state::initializing)
, m_state_listener(state_listener)
{
}

SocketAcceptWorker::~SocketAcceptWorker()
{
}

OFCondition SocketAcceptWorker::open(
    const somi::net::Address& address, unsigned int acceptTimeout, unsigned int transferTimeout, unsigned int backlog)
{
    m_acceptor_address = address;
    OFCondition cond = createNetworkAcceptor(acceptTimeout, transferTimeout, backlog, m_acceptor);

    acceptorState(cond, cond.good() ? acceptor_state::opened : acceptor_state::error);

    return cond;
}

void SocketAcceptWorker::transferTimeout(unsigned int transferTimeout)
{
    // передаём приёмнику новое рекомендуемое значение таймаута передачи данных для новых соединений
    if (m_acceptor.get())
        m_acceptor->transferTimeout(transferTimeout);
}

void SocketAcceptWorker::run()
{
    // если состояние ошибочное сразу покидаем контекст исполнения
    if (acceptorState() == acceptor_state::error)
        return;

    acceptorState(acceptor_state::starting);

    OFCondition cond = m_acceptor->accept(
        m_acceptor_address,
        [this]([[maybe_unused]] unsigned long uptime) -> bool
        {
            // разрешаем принимать новые подключения пока работа не отменена
            return !cancelled();
        },
        [this]([[maybe_unused]] const somi::net::Address& listen_address, const somi::net::Address& assigned_address)
        {
            {
                std::unique_lock lock(m_acceptor_mutex);
                m_acceptor_assigned_address = assigned_address;
            }
            acceptorState(acceptor_state::listening);

            // уведомляем о начале прослушивания на адресе
            onListenStart(m_acceptor_address, assigned_address);
        },
        [this](const somi::net::Address& calling,
            const somi::net::Address& called,
            std::unique_ptr<somi::net::Connection> con) -> bool
        {
            // передаём новое соединение потребителю
            onConnection(calling, called, std::move(con));
            return true;
        });

    bool notify_stop = acceptorState() == acceptor_state::listening;

    acceptorState(cond, cond.good() ? acceptor_state::finished : acceptor_state::error);

    if (notify_stop)
        onListenStop(m_acceptor_address);
}

OFCondition SocketAcceptWorker::createNetworkAcceptor(unsigned int acceptTimeout,
    unsigned int transferTimeout,
    unsigned int backlog,
    std::unique_ptr<somi::net::Acceptor>& acceptor) const
{
    acceptor = std::make_unique<somi::net::SocketAcceptor>(acceptTimeout, transferTimeout, backlog);
    return EC_Normal;
}

SocketAcceptManager::SocketAcceptManager(unsigned int max_workers,
    unsigned int wait_time_ms,
    unsigned int acceptTimeout,
    unsigned int transferTimeout,
    unsigned int backlog)
: somi::parallel::activemanager(max_workers, wait_time_ms)
, m_acceptTimeout(acceptTimeout)
, m_transferTimeout(transferTimeout)
, m_backlog(backlog)
{
}

SocketAcceptManager::~SocketAcceptManager()
{
}

void SocketAcceptManager::findAcceptWorker(const std::string& handler_uid, std::function<void(SocketAcceptWorker&)> reader)
{
    if (!reader)
        return;

    auto it = m_handlers.find(handler_uid);
    if (it == m_handlers.end())
        return;
    if (!it->second.worker_id.has_value())
        return;

    // используем базовый - неблокирующий метод
    somi::manager::getWorker(it->second.worker_id.value(),
        [&reader](somi::worker& w)
        {
            reader(static_cast<SocketAcceptWorker&>(w));
        });
}

void SocketAcceptManager::findAcceptWorker(const somi::net::Address& address, std::function<void(SocketAcceptWorker&)> reader)
{
    if (!reader)
        return;

    auto it = m_acceptors.find(address);
    if (it == m_acceptors.end())
        return;
    if (!it->second.worker_id.has_value())
        return;

    // используем базовый - неблокирующий метод
    somi::manager::getWorker(it->second.worker_id.value(),
        [&reader](somi::worker& w)
        {
            reader(static_cast<SocketAcceptWorker&>(w));
        });
}

void SocketAcceptManager::findAcceptWorker(
    const std::string& handler_uid, std::function<void(const SocketAcceptWorker&)> reader) const
{
    if (!reader)
        return;

    auto it = m_handlers.find(handler_uid);
    if (it == m_handlers.end())
        return;
    if (!it->second.worker_id.has_value())
        return;

    // используем базовый - неблокирующий метод
    somi::manager::getWorker(it->second.worker_id.value(),
        [&reader](const auto& w)
        {
            reader(static_cast<const SocketAcceptWorker&>(w));
        });
}

void SocketAcceptManager::findAcceptWorker(
    const somi::net::Address& address, std::function<void(const SocketAcceptWorker&)> reader) const
{
    if (!reader)
        return;

    auto it = m_acceptors.find(address);
    if (it == m_acceptors.end())
        return;
    if (!it->second.worker_id.has_value())
        return;

    // используем базовый - неблокирующий метод
    somi::manager::getWorker(it->second.worker_id.value(),
        [&reader](const auto& w)
        {
            reader(static_cast<const SocketAcceptWorker&>(w));
        });
}

void SocketAcceptManager::normalizeAcceptors()
{
    // формируем список уникальных TCP/UNIX адресов
    // исходя из параметров зарегистрированных обработчиков
    std::unordered_map<somi::net::Address, std::set<std::string>> uniq_addresses;
    for (auto it = m_handlers.begin(); it != m_handlers.end(); it++)
    {
        somi::net::Address addr;

        if (it->second.address.scheme().typeof() == somi::net::Scheme::Type::unix)
        {
            addr = it->second.address;
        }
        else
        {
            addr = somi::net::Address(
                somi::net::Scheme::Type::tcp, it->second.address.host(), it->second.address.port(), somi::net::Path());
        }

        auto it2 = uniq_addresses.find(addr);
        if (it2 == uniq_addresses.end())
        {
            uniq_addresses.emplace(addr, std::set<std::string>{ it->first });
        }
        else
            it2->second.insert(it->first);
    }


    // список идентификаторов уникальных сетевых ресурсов
    std::unordered_map<std::string, std::list<std::pair<somi::net::Address, std::set<std::string>>>> uniq_res;

    // формируем список уникальных сетевых ресурсов необходимых
    // для запуска всех приёмников
    for (const auto& [addr, uids] : uniq_addresses)
    {
        std::string res_id;

        if (addr.scheme().typeof() == somi::net::Scheme::Type::unix)
        {
            res_id = addr.path().toString();
        }
        else
        {
            res_id = addr.port().toString();
        }

        auto it = uniq_res.find(res_id);
        if (it == uniq_res.end())
        {
            uniq_res.emplace(
                res_id, std::list<std::pair<somi::net::Address, std::set<std::string>>>{ std::make_pair(addr, uids) });
        }
        else
        {
            it->second.emplace_back(addr, uids);
        }
    }

    // группируем ресурсы с поглощением привязанных к конкретным интерфейсам
    // более широковещательными
    std::unordered_map<somi::net::Address, _AcceptorState> acceptors;
    for (auto& [res_id, res_list] : uniq_res)
    {
        res_list.sort(
            [](const std::pair<somi::net::Address, std::set<std::string>>& res1,
                const std::pair<somi::net::Address, std::set<std::string>>& res2)
            {
                if (res1.first.host().typeof() == res2.first.host().typeof())
                    return res1.first.host().toString() < res2.first.host().toString();
                return (res1.first.host().typeof() == somi::net::Host::Type::any)
                    || (res1.first.host().typeof() == somi::net::Host::Type::anyknown);
            });

        if ((res_list.front().first.scheme().typeof() == somi::net::Scheme::Type::tcp)
            && ((res_list.front().first.host().typeof() == somi::net::Host::Type::any)
                || (res_list.front().first.host().typeof() == somi::net::Host::Type::anyknown)))
        {
            // первый адрес в списке - TCP широковещательный, всё приёмники ресурса размещаем на него
            _AcceptorState state;
            for (auto& r : res_list)
            {
                state.uids.merge(std::move(r.second));
            }

            // вычисляем рекомендованный таймаут для передачи данных
            state.transferTimeout = m_transferTimeout;
            for (const auto& uid : state.uids)
            {
                auto it = m_handlers.find(uid);
                if (it != m_handlers.end())
                    state.transferTimeout = std::min(state.transferTimeout, it->second.transferTimeout);
            }
            if (state.transferTimeout == 0)
                state.transferTimeout = m_transferTimeout;

            // проверяем есть ли уже работник
            findAcceptWorker(res_list.front().first,
                [&state](SocketAcceptWorker& w)
                {
                    // да, есть, прикрепляем его идентификатор
                    state.worker_id = w.getWorkerID();
                    // корректируем таймаут в настройках работника приёмника
                    w.transferTimeout(state.transferTimeout);
                });
            acceptors.emplace(res_list.front().first, state);
        }
        else
        {
            // каждый адрес - отдельный слушатель
            for (const auto& r : res_list)
            {
                _AcceptorState state;
                state.uids = r.second;
                // вычисляем рекомендованный таймаут для передачи данных
                state.transferTimeout = m_transferTimeout;
                for (const auto& uid : state.uids)
                {
                    auto it = m_handlers.find(uid);
                    if (it != m_handlers.end())
                        state.transferTimeout = std::min(state.transferTimeout, it->second.transferTimeout);
                }
                if (state.transferTimeout == 0)
                    state.transferTimeout = m_transferTimeout;
                // проверяем есть ли уже работник
                findAcceptWorker(r.first,
                    [&state](SocketAcceptWorker& w)
                    {
                        // да, есть, прикрепляем его идентификатор
                        state.worker_id = w.getWorkerID();
                        // корректируем таймаут в настройках работника приёмника
                        w.transferTimeout(state.transferTimeout);
                    });

                acceptors.emplace(r.first, state);
            }
        }
    }

    // регистрируем требуемые адреса приёмников
    m_acceptors = acceptors;
}

OFCondition SocketAcceptManager::acceptorAdd(
    const std::string& handler_uid, const somi::net::Address& address, unsigned int transferTimeout)
{
    auto lock = acquireManagerWriteLock();

    // (пере-)регистрируем идентификатор обработчика
    m_handlers[handler_uid] = _AcceptorHandlerParameters{ address, transferTimeout, std::nullopt };

    // перестраиваем таблицу адресов приёмников
    normalizeAcceptors();

    // нужно скорректировать значение таймаута передачи данных для приёмника связанного с добавленным

    return EC_Normal;
}

OFCondition SocketAcceptManager::acceptorRemove(const std::string& handler_uid)
{
    auto lock = acquireManagerWriteLock();

    // находим адрес обработчика
    auto it = m_handlers.find(handler_uid);
    if (it == m_handlers.end())
        return EC_IllegalParameter;

    // удаляем идентификатор обработчика
    m_handlers.erase(it);

    // перестраиваем таблицу адресов приёмников
    normalizeAcceptors();

    return EC_Normal;
}

OFCondition SocketAcceptManager::acceptorState(
    const std::string& handler_uid, SocketAcceptWorker::acceptor_state& state, somi::net::Address& assigned_address) const
{
    auto lock = acquireManagerReadLock();

    bool found = false;
    findAcceptWorker(handler_uid,
        [&found, &state, &assigned_address](const SocketAcceptWorker& w)
        {
            found = true;
            state = w.acceptorState();
            assigned_address = w.acceptorAssignedAddress();
        });
    return found ? EC_Normal : EC_IllegalParameter;
}

bool SocketAcceptManager::acceptorExists(const std::string& handler_uid) const
{
    auto lock = acquireManagerReadLock();
    bool found = false;
    findAcceptWorker(handler_uid,
        [&found]([[maybe_unused]] const SocketAcceptWorker& w)
        {
            found = true;
        });
    return found;
}

void SocketAcceptManager::manage()
{
    // на старте никаких блокировок нет

    // проходим по карте состояний полученных от приёмников
    {
        std::unordered_map<somi::net::Address, SocketAcceptWorker::State> acceptors_state;
        {
            // блокируем и забираем сразу все известные состояния
            std::unique_lock locker(m_acceptors_state_mutex);
            acceptors_state = std::move(m_acceptors_state);
        }
        // конвертируем адрес приёмника в список handler uid
        for (const auto& [address, state] : acceptors_state)
        {
            // работа со структурой m_acceptors не требует блокировок в этом месте
            auto it = m_acceptors.find(address);
            if (it != m_acceptors.end())
            {
                for (const auto& uid : it->second.uids)
                {
                    // вызываем оповещение для каждого найденного handler uid
                    // при этом вызове никакие ресурсы менеджера не заблокированы
                    onAcceptorState(uid, state);
                }
            }
        }
    }

    // ищем и останавливаем все ещё запущенные но уже не требуемые приёмники
    enumWorkers(
        [this](auto& w) -> bool
        {
            if (!w.isWorkDone() && !w.cancelled())
            {
                const SocketAcceptWorker& acceptWorker = static_cast<const SocketAcceptWorker&>(w);
                if (m_acceptors.count(acceptWorker.acceptorAddress()) == 0)
                {
                    w.cancel();
                }
            }
            return true;
        });

    somi::parallel::activemanager::manage();
}

std::unique_ptr<somi::worker> SocketAcceptManager::makeNextWorker(somi::worker::worker_id_t id)
{
    // ищем требуемый но еще незапущенный приёмник
    for (auto& [addr, state] : m_acceptors)
    {
        if (!state.worker_id.has_value())
        {
            // работник для приёмника отсутствует! надо создать

            // сначала выясним какое значение времени таймаута передачи данных
            // использовать для соединений принятых приёмником
            // результат есть минимальное значение из таймаутов всех конфигураций данного адреса
            // и таймаута указанного при создании менеджера приёмников
            unsigned int transferTimeout = m_transferTimeout;
            for (const auto& uid : state.uids)
            {
                auto it = m_handlers.find(uid);
                if (it != m_handlers.end())
                    transferTimeout = std::min(transferTimeout, it->second.transferTimeout);
            }
            std::unique_ptr<somi::worker> wptr;
            OFCondition cond = createAcceptWorker(
                id, addr, m_acceptTimeout, transferTimeout > 0 ? transferTimeout : m_transferTimeout, m_backlog, wptr);

            if (cond.good())
            {
                // регистрируем идентификатор нового работника в связанных структурах
                state.worker_id = id;
                for (const auto& uid : state.uids)
                {
                    auto it = m_handlers.find(uid);
                    if (it != m_handlers.end())
                        it->second.worker_id = id;
                }
            }
            else
            {
                wptr.reset();
                // запоминаем сведения о неудаче запуска
                std::unique_lock locker(m_acceptors_state_mutex);
                m_acceptors_state[addr] = { SocketAcceptWorker::acceptor_state::error, cond.text() };
            }
            return wptr;
        }
    }
    return nullptr;
}

void SocketAcceptManager::onWorkFinish(const somi::worker& w)
{
    // чистим идентификаторы остановившихся работников в связанных структурах
    const SocketAcceptWorker& acceptWorker = static_cast<const SocketAcceptWorker&>(w);
    for (auto& [key, value] : m_handlers)
    {
        if (value.worker_id.has_value() && value.worker_id == acceptWorker.getWorkerID())
        {
            value.worker_id.reset();
            break;
        }
    }
    for (auto& [key, value] : m_acceptors)
    {
        if (value.worker_id.has_value() && value.worker_id == acceptWorker.getWorkerID())
        {
            value.worker_id.reset();
            break;
        }
    }
}

void SocketAcceptManager::onSocketAcceptWorkerState(
    [[maybe_unused]] somi::worker::worker_id_t id, const somi::net::Address& address, const SocketAcceptWorker::State& state)
{
    // сохраняем состояние в промежуточной структуре
    std::unique_lock locker(m_acceptors_state_mutex);
    m_acceptors_state[address] = state;
}

// метод вызывается в контексте менеджера
void SocketAcceptManager::onAcceptorState(
    [[maybe_unused]] const std::string& handler_uid, [[maybe_unused]] const SocketAcceptWorker::State& state) const
{
}

OFCondition SocketAcceptManager::createAcceptWorker(uint64_t id,
    const somi::net::Address& address,
    unsigned int acceptTimeout,
    unsigned int transferTimeout,
    unsigned int backlog,
    std::unique_ptr<somi::worker>& accept_worker)
{
    auto ptr = std::make_unique<SocketAcceptWorker>(id, this);

    OFCondition cond = ptr->open(address, acceptTimeout, transferTimeout, backlog);
    if (cond.bad())
        return cond;

    accept_worker = std::move(ptr);

    return EC_Normal;
}

}
}
