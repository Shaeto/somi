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

#ifndef NSSOMI_IPCMANAGER_H
#define NSSOMI_IPCMANAGER_H

#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/ofstd/ofthread.h>

#include <somi/ipcevent.h>

#include <memory>
#include <list>
#include <unordered_map>
#include <semaphore>

class SomiIPCEventClerk;

// events dataabses manager
// keeps and manages list of connections
class SomiIPCEventManager : public OFThread
{
public:
    SomiIPCEventManager() : m_signal(1), m_work_done(false), m_cancelled(false)
    {
    }

    ~SomiIPCEventManager() override
    {
    }

    // get/allocate events storage by client name
    std::shared_ptr<SomiIPCEventClerk> open_connection(std::string name);

    bool addEvent(std::unique_ptr<SomiIPCEvent> event);

    void cancelWork();

    bool workCancelled() const
    {
        return m_cancelled;
    }

    bool workDone() const
    {
        return m_work_done;
    }

protected:
    // check list of connections and remove obsoleted
    void update();

private:
    std::binary_semaphore m_signal;
    std::mutex m_mutex;
    std::unordered_map<std::string, std::shared_ptr<SomiIPCEventClerk>> m_conns;

    volatile bool m_work_done;
    volatile bool m_cancelled;

    void run() override;
};

// in memory events database for single IPC client
class SomiIPCEventClerk
{
public:
    SomiIPCEventClerk(std::string name) : m_name(name), m_opened(false), m_time_closed(0)
    {
    }
    virtual ~SomiIPCEventClerk();

    size_t size();

    void push_front(std::unique_ptr<SomiIPCEvent> e);

    void push_back(std::unique_ptr<SomiIPCEvent> e);

    std::unique_ptr<SomiIPCEvent> pop_front();

    const std::string& get_name() const
    {
        return m_name;
    }

    void open()
    {
        m_opened = true;
    }

    void close()
    {
        m_time_closed = time(0);
        m_opened = false;
    }

    bool is_opened() const
    {
        return m_opened;
    }

    time_t time_closed() const
    {
        return m_time_closed;
    }

protected:
private:
    std::string m_name;
    volatile bool m_opened;
    std::list<SomiIPCEvent*> m_events;
    time_t m_time_closed;
    std::mutex m_mutex;
};

#endif
