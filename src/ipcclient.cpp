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
#include <somi/ipcclient.h>
#include <somi/ipcevent.h>
#include <somi/ipc.h>
#include <errno.h>
#include <stddef.h>
#include <string>

SomiIPCClient::SomiIPCClient(std::string name) : m_name(name)
{
    m_connect_timeout = 10;
    m_tcpPort = 0;
    m_sock = NULL;
}

SomiIPCClient::~SomiIPCClient()
{
    if (m_sock)
        delete m_sock;
}

bool SomiIPCClient::connect(unsigned int ms_timeout, std::string hostname, int port)
{
    if (m_sock)
    {
        delete m_sock;
    }

    m_connect_timeout = ms_timeout;
#ifndef _MSC_VER
    m_unix_socket.clear();
#endif
    m_hostname = hostname;
    if (!m_hostname.length())
        m_hostname = "127.0.0.1";
    m_tcpPort = port;
    m_sock = new SomiTCPSocket();

    if (!m_sock->create(TCP, false))
    {
        m_status_msg = "IPC Client. Failed to create tcp socket, errno=" + std::to_string(errno);
        delete m_sock;
        m_sock = NULL;
        return false;
    }

    if (!m_sock->connect(m_tcpPort, m_hostname, ms_timeout))
    {
        m_status_msg = "IPC Client. Failed to connect tcp port " + m_hostname + std::to_string(m_tcpPort)
            + ", errno=" + std::to_string(errno);
        delete m_sock;
        m_sock = NULL;
        return false;
    }

    if (!m_sock->writeString(m_name, ms_timeout))
    {
        m_status_msg = "IPC Client. Failed to send name " + m_name;
        delete m_sock;
        m_sock = NULL;

        return false;
    }

    m_status_msg.clear();

    return true;
}

#ifndef _MSC_VER
bool SomiIPCClient::connect(unsigned int ms_timeout, std::string unix_socket)
{
    if (m_sock)
    {
        delete m_sock;
    }

    m_connect_timeout = ms_timeout;
    m_hostname.clear();
    m_tcpPort = 0;
    m_unix_socket = unix_socket;

    m_sock = new SomiTCPSocket();

    if (!m_sock->create(UNIX, false))
    {
        m_status_msg = "IPC Client. Failed to create unix socket , errno=" + std::to_string(errno);
        delete m_sock;
        m_sock = NULL;
        return false;
    }

    if (!m_sock->connect(m_unix_socket.c_str(), ms_timeout))
    {
        m_status_msg = "IPC Client. Failed to connect unix socket " + m_unix_socket + ", errno=" + std::to_string(errno);
        delete m_sock;
        m_sock = NULL;

        return false;
    }

    if (!m_sock->writeString(m_name, ms_timeout))
    {
        m_status_msg = "IPC Client. Failed to send name " + m_name;
        delete m_sock;
        m_sock = NULL;

        return false;
    }

    m_status_msg.clear();

    return true;
}
#endif

void SomiIPCClient::disconnect()
{
    if (m_sock)
    {
        delete m_sock;
        m_sock = NULL;
    }
}

void SomiIPCClient::use_tcp_socket(unsigned int ms_timeout, std::string hostname, int port)
{
    m_connect_timeout = ms_timeout;
#ifndef _MSC_VER
    m_unix_socket.clear();
#endif
    m_hostname = hostname;
    m_tcpPort = port;
}

void SomiIPCClient::use_unix_socket(unsigned int ms_timeout, std::string unix_socket)
{
    m_connect_timeout = ms_timeout;
    m_hostname.clear();
    m_tcpPort = 0;
#ifndef _MSC_VER
    m_unix_socket = unix_socket;
#endif
}

bool SomiIPCClient::reconnect()
{
    if (m_tcpPort)
        return connect(m_connect_timeout, m_hostname, m_tcpPort);

#ifndef _MSC_VER
    if (m_unix_socket.length())
        return connect(m_connect_timeout, m_unix_socket);
#endif
    m_status_msg = "no available transports";

    return false;
}

bool SomiIPCClient::new_event(unsigned int ms_timeout, const SomiIPCEvent& e, bool can_reconnect)
{
    if (!m_sock || !m_sock->connected())
    {
        if (!can_reconnect || !reconnect())
            return false;
    }

    if (!m_sock->writeString("EVENT", ms_timeout))
        return false;

    return e.write(*m_sock, DEIPC_TIMEOUT_MSG);
}

bool SomiIPCClient::get_event(unsigned int ms_timeout, SomiIPCEvent*& event, bool can_reconnect)
{
    std::string cmd;

    if (!m_sock || !m_sock->connected())
    {
        if (!can_reconnect || !reconnect())
            return false;
    }

    if (m_sock->readString(cmd, ms_timeout))
    {
        if (cmd == "EVENT")
        {
            event = new SomiIPCEvent();

            if (!event || !event->read(*m_sock, ms_timeout))
            {
                // DCMIPC_ERROR(m_name << " failed to read event");
                if (event)
                    delete event;
                return false;
            }

            return true;
        }
    }
    return true;
}

bool SomiIPCClient::get_event(unsigned int ms_timeout, unsigned char*& packet, size_t& packet_size, bool can_reconnect)
{
    std::string cmd;

    if (!m_sock || !m_sock->connected())
    {
        if (!can_reconnect || !reconnect())
            return false;
    }

    if (m_sock->readString(cmd, ms_timeout))
    {
        if (cmd == "EVENT")
        {
            packet = nullptr;
            if (!SomiIPCEvent::readPacket(*m_sock, packet, packet_size, ms_timeout))
            {
                if (packet)
                    std::free(packet);
                // DCMIPC_ERROR(m_name << " failed to read event");
                return false;
            }

            return true;
        }
    }
    return true;
}

bool SomiIPCClient::connected() const
{
    return (m_sock && m_sock->connected()) ? true : false;
}
