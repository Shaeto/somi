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
public:
    SomiIPCEventPusher() noexcept
    {
    }

    virtual ~SomiIPCEventPusher()
    {
    }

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
