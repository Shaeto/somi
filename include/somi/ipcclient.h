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

#ifndef NSSOMI_IPCCLIENT_H
#define NSSOMI_IPCCLIENT_H

#include <string>

class SomiTCPSocket;
class SomiIPCEvent;

class SomiIPCClient
{
public:
    SomiIPCClient(std::string name);

    SomiIPCClient(const SomiIPCClient&) = delete;
    SomiIPCClient& operator=(const SomiIPCClient&) = delete;

    ~SomiIPCClient();

    bool connect(unsigned int ms_timeout, std::string hostname, int port);
#ifndef _MSC_VER
    bool connect(unsigned int ms_timeout, std::string unix_socket);
#endif
    void disconnect();

    bool new_event(unsigned int ms_timeout, const SomiIPCEvent& e, bool can_reconnect = true);
    bool get_event(unsigned int ms_timeout, SomiIPCEvent*& event, bool can_reconnect = true);
    bool get_event(unsigned int ms_timeout, unsigned char*& packet, size_t& packet_size, bool can_reconnect = true);

    void use_tcp_socket(unsigned int ms_timeout, std::string hostname, int port);
    void use_unix_socket(unsigned int ms_timeout, std::string unix_socket);

    const std::string& status_msg() const
    {
        return m_status_msg;
    }

    // check client connection status
    bool connected() const;

protected:
private:
    SomiTCPSocket* m_sock;
    std::string m_name;
    std::string m_status_msg;

    // tcp connect timeout milliseconds
    unsigned int m_connect_timeout;
    std::string m_hostname;
    int m_tcpPort;
#ifndef _MSC_VER
    std::string m_unix_socket;
#endif

    bool reconnect();
};

#endif
