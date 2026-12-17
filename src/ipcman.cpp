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

#include <somi/dcmipc.h>
#include <somi/ipcman.h>
#include <somi/utils/utils.h>
#include <dcmtk/oflog/logmacro.h>
#include <string.h>
#include <time.h>
#include <somi/ipcevent.h>
#include <mutex>
#include <chrono>
#include <list>
#include <memory>
#include <ostream>
#include <string>
#include <unordered_map>
#include <utility>

// get/allocate events storage by client name
std::shared_ptr<SomiIPCEventClerk> SomiIPCEventManager::open_connection(std::string name)
{
    std::unique_lock lock(m_mutex);

    std::shared_ptr<SomiIPCEventClerk> p;

    auto it = m_conns.find(name);
    if (it == m_conns.end())
    {
        p = std::make_shared<SomiIPCEventClerk>(name);
        m_conns[name] = p;
    }
    else
    {
        p = it->second;
    }

    if (p->is_opened())
    {
        return nullptr;
    }

    p->open();

    return p;
}

bool SomiIPCEventManager::addEvent(std::unique_ptr<SomiIPCEvent> event)
{
    if (event == nullptr)
        return false;

    std::unique_lock lock(m_mutex);

    size_t wildcard_pos = event->getRecipient().find('*');

    bool hasSent = false;

    if (wildcard_pos != std::string::npos)
    {
        for (const auto& c : m_conns)
        {
            // skip sender
            if (event->getSender() != c.second->get_name()
                && (!wildcard_pos || !strncmp(event->getRecipient().c_str(), c.second->get_name().c_str(), wildcard_pos)))
            {
                c.second->push_back(std::make_unique<SomiIPCEvent>(*event.get()));
                hasSent = true;
            }
        }
    }
    else
    {
        for (const auto& c : m_conns)
        {
            if (event->getRecipient() == c.second->get_name())
            {
                c.second->push_back(std::make_unique<SomiIPCEvent>(*event.get()));
                hasSent = true;
            }
        }
    }

    // temporary solution to prevent disk filling
    if (!hasSent || event->getRecipient().substr(0, 6) == "AUDIT-")
        event->remove();

    return true;
}

// check list of connections and remove obsoleted
void SomiIPCEventManager::update()
{
    std::unique_lock lock(m_mutex);

    time_t now = time(0);
    auto iter = m_conns.begin();
    auto end = m_conns.end();

    while (iter != end)
    {
        if (!iter->second->is_opened() && (now - iter->second->time_closed()) > 60 * 60)
        {
            if (iter->second->size())
            {
                // todo: add notification
                DCMIPC_WARN(
                    "Disconnected client " << iter->second->get_name() << " lost " << iter->second->size() << " events");
            }
            iter = m_conns.erase(iter);
        }
        else
            iter++;
    }
}

void SomiIPCEventManager::cancelWork()
{
    m_cancelled = true;
    m_signal.release();
}

void SomiIPCEventManager::run()
{
    uint64_t last_events_db_update = 0;

    while (!workCancelled())
    {
        m_signal.try_acquire_for(std::chrono::milliseconds(350));

        if ((getUpTimeSeconds() - last_events_db_update) > 60)
        {
            last_events_db_update = getUpTimeSeconds();
            update();
        }
    }

    std::unique_lock lock(m_mutex);
    for (const auto& e : m_conns)
    {
        if (e.second->size())
        {
            DCMIPC_WARN("On exit client " << e.second->get_name() << " lose " << e.second->size() << " events");
        }
    }
    m_work_done = true;
}

SomiIPCEventClerk::~SomiIPCEventClerk()
{
    for (auto& e : m_events)
    {
        if (e)
        {
            e->remove();
            delete e;
        }
    }
}

size_t SomiIPCEventClerk::size()
{
    std::unique_lock lock(m_mutex);

    return m_events.size();
}

void SomiIPCEventClerk::push_front(std::unique_ptr<SomiIPCEvent> e)
{
    std::unique_lock lock(m_mutex);

    m_events.push_front(e.release());
}

void SomiIPCEventClerk::push_back(std::unique_ptr<SomiIPCEvent> e)
{
    const std::unique_lock lock(m_mutex);

    m_events.push_back(e.release());
}

std::unique_ptr<SomiIPCEvent> SomiIPCEventClerk::pop_front()
{
    std::unique_lock lock(m_mutex);

    std::unique_ptr<SomiIPCEvent> e;

    if (!m_events.empty())
    {
        e.reset(m_events.front());
        m_events.erase(m_events.begin());
    }
    return e;
}
