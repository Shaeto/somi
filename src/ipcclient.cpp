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

bool SomiIPCClient::connect(int ms_timeout, std::string hostname, int port)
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
bool SomiIPCClient::connect(int ms_timeout, std::string unix_socket)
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

void SomiIPCClient::use_tcp_socket(int ms_timeout, std::string hostname, int port)
{
    m_connect_timeout = ms_timeout;
#ifndef _MSC_VER
    m_unix_socket.clear();
#endif
    m_hostname = hostname;
    m_tcpPort = port;
}

void SomiIPCClient::use_unix_socket(int ms_timeout, std::string unix_socket)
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

bool SomiIPCClient::new_event(int ms_timeout, const SomiIPCEvent& e, bool can_reconnect)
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

bool SomiIPCClient::get_event(int ms_timeout, SomiIPCEvent*& event, bool can_reconnect)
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

bool SomiIPCClient::get_event(int ms_timeout, unsigned char*& packet, size_t& packet_size, bool can_reconnect)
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
            if (!SomiIPCEvent::readPacket(*m_sock, packet, packet_size, ms_timeout))
            {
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
