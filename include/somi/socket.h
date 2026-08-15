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

#ifndef NSSOMI_SOCKETS_H
#define NSSOMI_SOCKETS_H

#include <stdint.h>
#include <stddef.h>
#include <string>

enum DSYS_SOCK_TYPE
{
    TCP = 0
#ifndef _MSC_VER
    ,
    UNIX
#endif
};

#ifndef _MSC_VER
#define SOCKET int
#endif

class SomiTCPSocket
{
public:
    SomiTCPSocket();
    virtual ~SomiTCPSocket();

    /// create tcp socket
    bool create(DSYS_SOCK_TYPE nType, bool blocking = true, bool nodelay = true, bool cloexec = true);

#ifndef _MSC_VER
    /// create unix socket and bind to file name
    bool create(const char* filename, bool blocking = true);
#endif

    /// create tcp socket and bind to port
    bool create(int nPort, bool blocking = true);

    bool attach(SomiTCPSocket& sock);

    bool listen();
    bool waitConnection(int ms_timeout);
    bool accept();

    bool set_blocking(bool block);

    bool connect(int nPort, std::string Hostname, int ms_timeout = 0);

#ifndef _MSC_VER
    bool connect(std::string filename, int ms_timeout = 0);
#endif

    size_t send(const void* Message, size_t nLength, int ms_timeout);
    size_t recv(void* Buffer, size_t nLength, int ms_timeout);

    bool close();
    bool inboundClose();
    bool connected() const
    {
        return m_connected;
    }
    bool writeByte(unsigned char i, int ms_timeout);
    bool writeInt(uint32_t i, int ms_timeout);
    bool writeString(const std::string& str, int ms_timeout);
    bool writeBuf(const unsigned char* buf, size_t size, int ms_timeout);

    bool readString(std::string& str, int ms_timeout);

    bool readByte(unsigned char& c, int ms_timeout);
    bool readInt(uint32_t& value, int ms_timeout);
    bool readBuf(unsigned char* buf, size_t size, int ms_timeout);

protected:
#ifdef _MSC_VER
    int
#else
    SOCKET
#endif
    getSockFD() const
    {
        return sockfd;
    }
    int get_num_avail_bytes(size_t& bytes, int ms_timeout);

    int wait_send_avail(int ms_timeout);

    void close_socket_on_exit(bool enable)
    {
        m_close_on_exit = enable;
    }

private:
#ifdef _MSC_VER
    int
#else
    SOCKET
#endif
        sockfd,
        newfd;

    bool m_connected;
    bool m_block_mode;
    // set 'close on exec' flag
    bool m_cloexec;
    bool m_close_on_exit;
};

#endif
