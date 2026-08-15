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
