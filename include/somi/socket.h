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
    bool create(const std::string& filename, bool blocking = true);
#endif

    /// create tcp socket and bind to port
    bool create(unsigned int nPort, bool blocking = true);

    bool attach(SomiTCPSocket& sock);

    bool listen();
    bool waitConnection(unsigned int ms_timeout);
    bool accept();

    bool set_blocking(bool block);

    bool connect(int nPort, std::string Hostname, unsigned int ms_timeout = 0);

#ifndef _MSC_VER
    bool connect(std::string filename, unsigned int ms_timeout = 0);
#endif

    size_t send(const void* Message, size_t nLength, unsigned int ms_timeout);
    size_t recv(void* Buffer, size_t nLength, unsigned int ms_timeout);

    bool close();
    bool inboundClose();
    bool connected() const
    {
        return m_connected;
    }
    bool writeByte(unsigned char i, unsigned int ms_timeout);
    bool writeInt(uint32_t i, unsigned int ms_timeout);
    bool writeString(const std::string& str, unsigned int ms_timeout);
    bool writeBuf(const unsigned char* buf, size_t size, unsigned int ms_timeout);

    bool readString(std::string& str, unsigned int ms_timeout);

    bool readByte(unsigned char& c, unsigned int ms_timeout);
    bool readInt(uint32_t& value, unsigned int ms_timeout);
    bool readBuf(unsigned char* buf, size_t size, unsigned int ms_timeout);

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
    int get_num_avail_bytes(size_t& bytes, unsigned int ms_timeout);

    int wait_send_avail(unsigned int ms_timeout);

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
