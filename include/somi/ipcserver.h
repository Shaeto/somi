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

#ifndef NSSOMI_IPCSERVER_H
#define NSSOMI_IPCSERVER_H

#include <dcmtk/config/osconfig.h>
#include <dcmtk/ofstd/ofstring.h>
#include <dcmtk/ofstd/ofthread.h>

#include <somi/ipcman.h>

#include <list>

class SomiTCPSocket;

class SomiIPCEventPusher
{
protected:
    friend class SomiIPCServerEventSender;

    virtual bool pushEvent([[maybe_unused]] const SomiIPCEvent& event)
    {
        return false;
    }
};

class SomiIPCServerEventSender : public OFThread
{
public:
    SomiIPCServerEventSender(SomiIPCEventPusher* pusher, std::shared_ptr<SomiIPCEventClerk> dbcon);

    ~SomiIPCServerEventSender() override;

    void cancelWork()
    {
        m_cancelled = true;
    }

    bool workCancelled() const
    {
        return m_cancelled;
    }

    void addEvent(std::unique_ptr<SomiIPCEvent> event);

protected:
private:
    volatile bool m_cancelled;

    std::mutex m_mutex;
    std::binary_semaphore m_signal;

    std::shared_ptr<SomiIPCEventClerk> m_dbcon;
    SomiIPCEventPusher* m_pusher;

    void run() override;
};

class SomiIPCServer : public OFThread, public SomiIPCEventPusher
{
public:
    SomiIPCServer(SomiTCPSocket& s, SomiIPCEventManager& db);
    ~SomiIPCServer() override;

    void cancelWork();

    bool workCancelled() const
    {
        return m_cancelled;
    }

    bool workDone() const
    {
        return m_work_done;
    }

    const std::string& getName() const
    {
        return m_name;
    }

    bool isConnected() const
    {
        return m_connected;
    }

protected:
    bool pushEvent(const SomiIPCEvent& event) override;

private:
    volatile bool m_work_done;
    volatile bool m_cancelled;
    volatile bool m_connected;

    std::string m_name;

    SomiTCPSocket* m_sock;

    SomiIPCServerEventSender* m_sender;
    SomiIPCEventManager& m_db;

    void run() override;
};

#endif
