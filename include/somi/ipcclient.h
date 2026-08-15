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

    bool connect(int ms_timeout, std::string hostname, int port);
#ifndef _MSC_VER
    bool connect(int ms_timeout, std::string unix_socket);
#endif
    void disconnect();

    bool new_event(int ms_timeout, const SomiIPCEvent& e, bool can_reconnect = true);
    bool get_event(int ms_timeout, SomiIPCEvent*& event, bool can_reconnect = true);
    bool get_event(int ms_timeout, unsigned char*& packet, size_t& packet_size, bool can_reconnect = true);

    void use_tcp_socket(int ms_timeout, std::string hostname, int port);
    void use_unix_socket(int ms_timeout, std::string unix_socket);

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
    int m_connect_timeout;
    std::string m_hostname;
    int m_tcpPort;
#ifndef _MSC_VER
    std::string m_unix_socket;
#endif

    bool reconnect();
};

#endif
