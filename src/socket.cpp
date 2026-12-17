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
#include <features.h>
#include <string.h>
#include <sys/select.h>
#include <sys/time.h>

#ifndef _MSC_VER
#include <unistd.h>
#endif

#include <sys/types.h>
#include <fcntl.h>

#ifdef _MSC_VER

#include <WinSock2.h>
#include <Ws2tcpip.h>

/* Define `ssize_t' to `long' if <sys/types.h> does not define. */
#define ssize_t long

#endif

#ifndef _MSC_VER
#include <netinet/in.h>
#ifdef __linux__
#include <linux/sockios.h>
#endif
#include <netinet/tcp.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <netdb.h>
#include <arpa/inet.h>
#endif

#if !defined(_POSIX_C_SOURCE) || defined(_DARWIN_C_SOURCE)
#define MSG_NOSIGNAL SO_NOSIGPIPE
#endif

[[nodiscard]] constexpr bool is_would_block(int err) noexcept
{
    return err == EAGAIN
#if EAGAIN != EWOULDBLOCK
        || err == EWOULDBLOCK
#endif
        ;
}

SomiTCPSocket::SomiTCPSocket()
{
    m_connected = false;
    m_block_mode = true;
    m_close_on_exit = true;
    m_cloexec = true;
    sockfd = newfd = -1;
}

SomiTCPSocket::~SomiTCPSocket()
{
    close();
}

bool SomiTCPSocket::create(DSYS_SOCK_TYPE nType, bool blocking, bool nodelay, bool cloexec)
{
    m_cloexec = cloexec;

    /*
     * Get a socket to work with.  This socket will
     * be in the UNIX or TCP domain, and will be a
     * stream socket.
     */
#ifdef SOCK_CLOEXEC
    sockfd
        = socket(nType == TCP ? AF_INET : AF_UNIX, (cloexec ? SOCK_CLOEXEC : 0) | SOCK_STREAM, nType == TCP ? IPPROTO_TCP : 0);
#else
    sockfd = socket(nType == TCP ? AF_INET : AF_UNIX, SOCK_STREAM, nType == TCP ? IPPROTO_TCP : 0);
#endif
    if (sockfd == -1)
        return false;

    if (!blocking)
        set_blocking(false);

    if (nType == TCP)
    {
        int flag = 1;
        if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<char*>(&flag), sizeof(flag)) < 0)
        {
            return false;
        }

        if (nodelay)
        {
            setsockopt(sockfd, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char*>(&flag), sizeof(flag));
        }
    }

    return true;
}

#ifndef _MSC_VER
bool SomiTCPSocket::create(const std::string& filename, bool blocking)
{
    socklen_t len;
    struct sockaddr_un saun;

    if (!create(UNIX, blocking))
        return false;

    /*
     * Create the address we will be binding to.
     */
    saun.sun_family = AF_UNIX;
    strncpy(saun.sun_path, filename.c_str(), sizeof(saun.sun_path) - 1);
    saun.sun_path[sizeof(saun.sun_path) - 1] = '\0';

    /*
     * Try to bind the address to the socket.  We
     * unlink the name first so that the bind won't
     * fail.
     *
     * The third argument indicates the "length" of
     * the structure, not just the length of the
     * socket name.
     */
    ::unlink(filename.c_str());
    len = static_cast<socklen_t>(sizeof(saun.sun_family) + strlen(saun.sun_path));

    if (bind(sockfd, reinterpret_cast<sockaddr*>(&saun), len) < 0)
    {
        close();
        return false;
    }

    m_connected = true;

    return true;
}
#endif

bool SomiTCPSocket::create(unsigned int nPort, bool blocking)
{
    if (!create(TCP, blocking))
        return false;

    struct sockaddr_in in;

#ifdef bzero
    bzero(reinterpret_cast<char*>(&in), sizeof(in));
#else
    memset(reinterpret_cast<char*>(&in), 0, sizeof(in));
#endif
    in.sin_family = AF_INET;
    in.sin_port = htons(static_cast<uint16_t>(nPort));
#ifndef _MSC_VER
    in.sin_addr.s_addr = inet_addr("127.0.0.1");
#else
    InetPtonA(AF_INET, "127.0.0.1", &in.sin_addr.s_addr);
#endif
    //    in.sin_addr.s_addr = INADDR_ANY;
    //    memset(in.sin_zero, 0, 8);

    if (bind(sockfd, reinterpret_cast<struct sockaddr*>(&in), sizeof(struct sockaddr)) < 0)
    {
        return false;
    }

    m_connected = true;

    return true;
}

bool SomiTCPSocket::attach(SomiTCPSocket& sock)
{
    sockfd = sock.newfd;
    m_block_mode = sock.m_block_mode;
    m_cloexec = sock.m_cloexec;

    sock.newfd = -1;

    if (sockfd < 0)
        return false;

    m_connected = true;

    if (!m_block_mode)
        set_blocking(false);

    return true;
}


bool SomiTCPSocket::connect(int nPort, std::string Hostname, unsigned int ms_timeout)
{
    struct sockaddr_in in;

    memset(&in, 0, sizeof(in));

    struct addrinfo gai_hints;
    struct addrinfo* gai_result;

    memset(&gai_hints, 0, sizeof(struct addrinfo));
    gai_hints.ai_family = AF_INET;       /* Allow IPv4 or IPv6 */
    gai_hints.ai_socktype = SOCK_STREAM; /* Datagram socket */
    gai_hints.ai_protocol = IPPROTO_TCP; /* Any protocol */
    gai_hints.ai_canonname = NULL;
    gai_hints.ai_addr = NULL;
    gai_hints.ai_next = NULL;

    int gai_ret = getaddrinfo(Hostname.c_str(), 0, &gai_hints, &gai_result);
    if (gai_ret)
    {
        return false;
    }
    (void) memcpy(&in, gai_result->ai_addr, static_cast<size_t>(gai_result->ai_addrlen));

    in.sin_port = htons(static_cast<uint16_t>(nPort));

    freeaddrinfo(gai_result);

    //    in.sin_addr = *(reinterpret_cast<struct in_addr *>(Host)->h_addr);

    if (::connect(sockfd, reinterpret_cast<struct sockaddr*>(&in), sizeof(in)) == -1)
    {
#ifdef _MSC_VER
        if (!m_block_mode && WSAGetLastError() == WSAEWOULDBLOCK)
#else
        if (!m_block_mode && errno == EINPROGRESS)
#endif
        {
            fd_set wr_fds, ex_fds;
            struct timeval timeout;

            timeout.tv_sec = ms_timeout / 1000;
            timeout.tv_usec = (ms_timeout % 1000) * 1000;

            FD_ZERO(&wr_fds);
            FD_ZERO(&ex_fds);
            FD_SET(sockfd, &wr_fds);
            FD_SET(sockfd, &ex_fds);

            if (select(sockfd + 1, NULL, &wr_fds, &ex_fds, &timeout) > 0)
            {
                if (FD_ISSET(sockfd, &wr_fds) && !FD_ISSET(sockfd, &ex_fds))
                {
                    m_connected = true;
                    return true;
                }
#if 0
                int lasterror;
                socklen_t optlen = sizeof(lasterror);
                int err = getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &lasterror, &optlen);
                if (!err && !lasterror)
                {
                    return true;
                }
#endif
            }
        }
        m_connected = false;

        return false;
    }

    m_connected = true;

    return true;
}

#ifndef _MSC_VER
bool SomiTCPSocket::connect(std::string filename, unsigned int ms_timeout)
{
    struct sockaddr_un saun;

    memset(&saun, 0, sizeof(saun));

    saun.sun_family = AF_UNIX;
    strncpy(saun.sun_path, filename.c_str(), sizeof(saun.sun_path) - 1);
    saun.sun_path[sizeof(saun.sun_path) - 1] = '\0';

    if (::connect(sockfd, reinterpret_cast<struct sockaddr*>(&saun), sizeof(saun)) == -1)
    {
        if (!m_block_mode && errno == EINPROGRESS)
        {
            fd_set wr_fds;
            struct timeval timeout;

            timeout.tv_sec = 0;
            timeout.tv_usec = ms_timeout * 1000;

            FD_ZERO(&wr_fds);
            FD_SET(sockfd, &wr_fds);

            if (select(sockfd + 1, NULL, &wr_fds, 0, &timeout) > 0)
            {
                int lasterror;
                socklen_t optlen = sizeof(lasterror);
                int err = getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &lasterror, &optlen);
                if (!err && !lasterror)
                {
                    return true;
                }
            }
        }
        return false;
    }

    m_connected = true;

    return true;
}
#endif

size_t SomiTCPSocket::send(const void* Message, size_t nLength, unsigned int ms_timeout)
{
    size_t avb = nLength, bytes = 0;
    ssize_t Bytes_Sent;

    do
    {
#ifdef _MSC_VER
        if (newfd < 0)
            Bytes_Sent = ::send(sockfd, reinterpret_cast<const char*>(Message), avb, 0);
        else
            Bytes_Sent = ::send(newfd, reinterpret_cast<const char*>(Message), avb, 0);
#else
        if (newfd < 0)
            Bytes_Sent = ::send(sockfd, reinterpret_cast<const char*>(Message), avb, MSG_NOSIGNAL);
        else
            Bytes_Sent = ::send(newfd, reinterpret_cast<const char*>(Message), avb, MSG_NOSIGNAL);
#endif

        if (Bytes_Sent < 0)
        {
            int send_err = errno;
            if (!m_block_mode && is_would_block(send_err))
            {
                if (wait_send_avail(ms_timeout) < 0)
                {
                    m_connected = false;
                    return 0;
                }
            }
            else
            {
                m_connected = false;
                return 0;
            }
            avb = nLength - bytes;
        }
        else
        {
            bytes += static_cast<size_t>(Bytes_Sent);
            if (bytes < nLength)
            {
                Message = (reinterpret_cast<const char*>(Message)) + Bytes_Sent;

                if (!m_block_mode && wait_send_avail(ms_timeout) < 0)
                {
                    m_connected = false;
                    return 0;
                }
                avb = nLength - bytes;
            }
        }
    } while (bytes < nLength);

    return bytes;
}

size_t SomiTCPSocket::recv(void* Buffer, size_t nLength, unsigned int ms_timeout)
{
    size_t avb = nLength, bytes = 0;
    ssize_t Bytes_Recv;

    do
    {
#ifdef _MSC_VER
        if (newfd < 0)
            Bytes_Recv = ::recv(sockfd, reinterpret_cast<char*>(Buffer), avb, 0);
        else
            Bytes_Recv = ::recv(newfd, reinterpret_cast<char*>(Buffer), avb, 0);
#else
        if (newfd < 0)
            Bytes_Recv = ::recv(sockfd, reinterpret_cast<char*>(Buffer), avb, MSG_NOSIGNAL);
        else
            Bytes_Recv = ::recv(newfd, reinterpret_cast<char*>(Buffer), avb, MSG_NOSIGNAL);
#endif

        if (Bytes_Recv < 0)
        {
            int recv_err = errno;
            if (!m_block_mode && is_would_block(recv_err))
            {
                if (get_num_avail_bytes(avb, ms_timeout) < 0 || !avb)
                {
                    return 0;
                }
                avb = (bytes + avb) > nLength ? (nLength - bytes) : avb;
            }
            else
            {
                m_connected = false;
                return 0;
            }
        }
        else
        {
            bytes += static_cast<size_t>(Bytes_Recv);
            if (bytes < nLength)
            {
                Buffer = (reinterpret_cast<char*>(Buffer)) + Bytes_Recv;

                if (!m_block_mode && ms_timeout)
                {
                    if (get_num_avail_bytes(avb, ms_timeout) < 0 || !avb)
                    {
                        return 0;
                    }
                    avb = (bytes + avb) > nLength ? (nLength - bytes) : avb;
                }
                else
                {
                    avb = nLength - bytes;
                }
            }
        }
    } while (bytes < nLength);

    return bytes;
}

bool SomiTCPSocket::writeByte(unsigned char i, unsigned int ms_timeout)
{
    if (!m_connected)
        return false;

    return this->send(&i, 1, ms_timeout) == 1;
}

bool SomiTCPSocket::writeInt(uint32_t i, unsigned int ms_timeout)
{
    if (!m_connected)
        return false;

    return this->send(&i, 4, ms_timeout) == 4;
}

bool SomiTCPSocket::writeBuf(const unsigned char* buf, size_t size, unsigned int ms_timeout)
{
    if (!m_connected)
        return false;

    return this->send(buf, size, ms_timeout) == size;
}

bool SomiTCPSocket::writeString(const std::string& str, unsigned int ms_timeout)
{
    uint32_t len = static_cast<uint32_t>(str.length());
    uint32_t crc = 0x91763863;

    if (!m_connected)
        return false;

    if (!writeInt(crc, ms_timeout))
        return false;

    if (!writeInt(len, ms_timeout))
        return false;

    if (len > 0)
        return this->send(str.c_str(), len, ms_timeout);

    return true;
}

bool SomiTCPSocket::readString(std::string& str, unsigned int ms_timeout)
{
    uint32_t len = 0, crc = 0;

    if (!m_connected)
        return false;

    if (!readInt(crc, ms_timeout) || crc != 0x91763863)
        return false;

    if (!readInt(len, ms_timeout))
        return false;

    str.resize(len);

    if (len)
    {
        readBuf(reinterpret_cast<unsigned char*>(str.data()), len, ms_timeout);
    }
    return true;
}

bool SomiTCPSocket::readByte(unsigned char& c, unsigned int ms_timeout)
{
    if (!m_connected)
        return false;

    return this->recv(&c, 1, ms_timeout) == 1;
}

bool SomiTCPSocket::readInt(uint32_t& value, unsigned int ms_timeout)
{
    return this->recv(&value, 4, ms_timeout) == 4;
}

bool SomiTCPSocket::readBuf(unsigned char* buf, size_t size, unsigned int ms_timeout)
{
    return this->recv(buf, size, ms_timeout) == size;
}

bool SomiTCPSocket::close()
{
    if (m_close_on_exit)
    {
        int Result1 = 0, Result2 = 0;
#ifdef _MSC_VER
        if (newfd >= 0)
            Result1 = closesocket(newfd);

        if (sockfd >= 0)
            Result2 = closesocket(sockfd);
#else
        if (newfd >= 0)
        {
            Result1 = ::close(newfd);
            newfd = -1;
        }

        if (sockfd >= 0)
        {
            Result2 = ::close(sockfd);
            sockfd = -1;
        }
#endif
        if (Result1 < 0 || Result2 < 0)
            return false;
    }

    m_connected = false;

    return true;
}

bool SomiTCPSocket::inboundClose()
{
    if (newfd < 0)
        return false;

    int Result;
#ifdef _MSC_VER
    Result = closesocket(newfd);
#else
    Result = ::close(newfd);
#endif

    if (Result == -1)
        return false;

    newfd = -1;

    return true;
}


bool SomiTCPSocket::set_blocking(bool block)
{
#if defined(O_NONBLOCK)
    int flags;

    if (-1 == (flags = fcntl(sockfd, F_GETFL, 0)))
        flags = 0;

    if (!block)
        flags |= O_NONBLOCK;
    else
        flags &= ~O_NONBLOCK;

    if (fcntl(sockfd, F_SETFL, flags) < 0)
        return false;
#else

#ifdef _MSC_VER
    unsigned long on = block ? 0 : 1;

    if (ioctlsocket(sockfd, FIONBIO, &on) < 0)
    {
        return false;
    }
#else
    int flags = block ? 1 : 0;
    if (ioctl(sockfd, FIOBIO, &flags) < 0)
        return false;
#endif

#endif

    m_block_mode = block;

    return true;
}

bool SomiTCPSocket::listen()
{
    if (::listen(sockfd, 5) == -1)
    {
        return false;
    }
    return true;
}

bool SomiTCPSocket::waitConnection(unsigned int ms_timeout)
{
    fd_set Writer, Reader;
    timeval timeout;

    FD_ZERO(&Reader);
    FD_ZERO(&Writer);

    // Check for connection attempts.
    FD_SET(sockfd, &Reader);

    timeout.tv_sec = 0;
    timeout.tv_usec = ms_timeout * 1000;

    if (::select(sockfd + 1, &Reader, &Writer, NULL, &timeout) == -1)
    {
        m_connected = false;
        return false;
    }
    if (FD_ISSET(sockfd, &Reader))
    {
        return true;
    }
    return false;
}

bool SomiTCPSocket::accept()
{
    struct sockaddr_in addr;
#ifdef _MSC_VER
    int sin_size = sizeof(struct sockaddr_in);
#else
    socklen_t sin_size = sizeof(struct sockaddr_in);
#endif

    if ((newfd = ::accept(sockfd, reinterpret_cast<struct sockaddr*>(&addr), &sin_size)) == -1)
    {
        return false;
    }

    if (m_cloexec)
    {
#ifdef FD_CLOEXEC
        int flags = fcntl(newfd, F_GETFD);
        if (flags != -1)
        {
            flags |= FD_CLOEXEC;
            if (fcntl(newfd, F_SETFD, flags) == -1)
            {
                /* Handle error */
            }
        }
#endif
    }

    return true;
}

int SomiTCPSocket::get_num_avail_bytes(size_t& bytes, unsigned int ms_timeout)
{
    fd_set Reader;
    struct timeval timeout;

    SOCKET myfd = newfd < 0 ? sockfd : newfd;

    FD_ZERO(&Reader);

    // Check for connection attempts.
    FD_SET(myfd, &Reader);

    timeout.tv_sec = 0;
    timeout.tv_usec = ms_timeout * 1000;

    if (::select(myfd + 1, &Reader, NULL, NULL, &timeout) == -1)
    {
        m_connected = false;
        return -2;
    }
    if (FD_ISSET(myfd, &Reader))
    {
        bytes = 0;
#ifdef _MSC_VER
        unsigned long on;
        if (ioctlsocket(myfd, FIONREAD, &on) < 0)
            return -1;
        bytes = on;
#else
        int bytesAvailable = 0;
#ifdef __linux__
        if (ioctl(myfd, SIOCINQ, &bytesAvailable) < 0)
            return -1;
#else
        if (ioctl(myfd, FIONREAD, &bytesAvailable) < 0)
            return -1;
#endif
        if (bytesAvailable >= 0)
            bytes = static_cast<size_t>(bytesAvailable);
#endif
        if (bytes == 0)
            m_connected = false;

        return 0;
    }
    // timeout
    return -1;
}

int SomiTCPSocket::wait_send_avail(unsigned int ms_timeout)
{
    fd_set Writer;
    struct timeval timeout;

    SOCKET myfd = newfd < 0 ? sockfd : newfd;

    FD_ZERO(&Writer);

    // Check for connection attempts.
    FD_SET(myfd, &Writer);

    timeout.tv_sec = 0;
    timeout.tv_usec = ms_timeout * 1000;

    if (::select(myfd + 1, NULL, &Writer, NULL, &timeout) == -1)
    {
        m_connected = false;
        return -2;
    }
    if (FD_ISSET(myfd, &Writer))
    {
        return 0;
    }
    // timeout
    return -1;
}
