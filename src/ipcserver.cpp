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

#include <somi/socket.h>
#include <somi/dcmipc.h>
#include <somi/ipc.h>
#include <somi/ipcserver.h>
#include <somi/ipcevent.h>
#include <somi/utils/utils.h>
#include <dcmtk/oflog/logmacro.h>
#include <stddef.h>
#include <somi/ipcman.h>
#include <chrono>
#include <memory>
#include <ostream>
#include <string>
#include <utility>

SomiIPCServerEventSender::SomiIPCServerEventSender(SomiIPCEventPusher* pusher, std::shared_ptr<SomiIPCEventClerk> dbcon)
: m_cancelled(false)
, m_signal(1)
, m_dbcon(dbcon)
, m_pusher(pusher)
{
}

SomiIPCServerEventSender::~SomiIPCServerEventSender()
{
}

void SomiIPCServerEventSender::addEvent(std::unique_ptr<SomiIPCEvent> event)
{
    m_dbcon->push_back(std::move(event));
    m_signal.release();
}

void SomiIPCServerEventSender::run()
{
    bool contpush = false;

    while (!workCancelled())
    {
        if (!contpush)
            m_signal.try_acquire_for(std::chrono::milliseconds(350));

        if (workCancelled())
            break;

        size_t qs = m_dbcon->size();
        if (qs)
        {
            auto e = m_dbcon->pop_front();
            if (e)
            {
                if (m_pusher->pushEvent(static_cast<const SomiIPCEvent&>(*e.get())))
                {
                    contpush = qs >= 2 ? true : false;
                }
                else
                {
                    contpush = false;
                    // return unsent message back to queue
                    m_dbcon->push_front(std::move(e));
                }
            }
            else
                contpush = false;
        }
        else
        {
            contpush = false;
        }
    }
}

SomiIPCServer::SomiIPCServer(SomiTCPSocket& s, SomiIPCEventManager& db)
: m_work_done(false)
, m_cancelled(false)
, m_connected(false)
, m_db(db)
{
    m_sender = NULL;

    m_sock = new SomiTCPSocket();
    m_sock->attach(s);
}

SomiIPCServer::~SomiIPCServer()
{
    delete m_sender;

    if (m_sock)
        delete m_sock;
}

void SomiIPCServer::cancelWork()
{
    m_cancelled = true;
}

void SomiIPCServer::run()
{
    std::string cmd;
    std::shared_ptr<SomiIPCEventClerk> db_conn;

    if (!m_sock->readString(m_name, DEIPC_TIMEOUT_MSG))
    {
        DCMIPC_WARN("Invalid or anonymous client tried to connect!");
        goto done;
    }

    db_conn = m_db.open_connection(m_name);
    if (db_conn.get() == nullptr)
    {
        DCMIPC_WARN("New client " << m_name << " is tried to connect but this connection name is already taken");
        goto done;
    }

    DCMIPC_WARN("New client connected: " << m_name << " (queue size is " << db_conn->size() << " events)");

    m_sender = new SomiIPCServerEventSender(this, db_conn);
    m_sender->start();

    m_connected = true;

    while (!workCancelled() && m_sock->connected())
    {
        if (m_sock->readString(cmd, DEIPC_TIMEOUT_MSG))
        {
            if (cmd == "EVENT")
            {
                std::unique_ptr<SomiIPCEvent> e = std::make_unique<SomiIPCEvent>();

                if (e->read(*m_sock, DEIPC_TIMEOUT_MSG))
                {
                    if (!e->getUid().length())
                    {
                        std::string new_uid;

                        if (!createGUID(new_uid))
                            DCMIPC_WARN("Failed to generate event uid");
                        else
                            e->setUid(new_uid);
                    }

                    e->setSender(m_name);

                    DCMIPC_DEBUG("Received new event: " << e->getInfo() << " from '" << m_name << "'");

                    m_db.addEvent(std::move(e));
                }
                else
                {
                    DCMIPC_WARN("Failed to read message from client " << m_name.c_str());
                }
            }
        }
    }

    DCMIPC_WARN("Client disconnected: " << m_name);
done:

    if (m_sender)
    {
        m_sender->cancelWork();
        m_sender->join();
    }

    if (db_conn)
        db_conn->close();

    m_connected = false;
    m_work_done = true;
}

bool SomiIPCServer::pushEvent(const SomiIPCEvent& event)
{
    DCMIPC_DEBUG("Sending event " << event.getInfo() << " to '" << m_name << "'");

    if (!m_sock->writeString("EVENT", DEIPC_TIMEOUT_MSG))
        return false;

    return event.write(*m_sock, DEIPC_TIMEOUT_MSG);
}
