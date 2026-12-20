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

#include <somi/config.h>
#include <somi/error.h>
#include <somi/net/error.h>
#include <somi/net/socket.h>
#include <somi/utils/utils.h>
#include <dcmtk/ofstd/ofsockad.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/ofstd/ofstd.h>
#include <arpa/inet.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oferror.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdint.h>
#include <string.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <somi/net/address.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <afunix.h>
#else
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

#include <fcntl.h>
#include <netdb.h>

#ifdef HAVE_POLL_H
#include <poll.h>
#endif

#include <netinet/tcp.h> /* for TCP_NODELAY */
#include <filesystem>
#include <functional>
#include <sstream>
#include <string>
#include <system_error>

namespace somi
{

namespace net
{

static OFCondition remove_socket(const struct sockaddr_un& addr)
{
    std::filesystem::path socket_path(addr.sun_path);
    std::error_code ec;

    // Проверяем, существует ли файл, и удаляем его
    if (std::filesystem::exists(socket_path, ec))
    {
        std::filesystem::remove(socket_path, ec);

        if (ec)
            return makeOFCondition(OFM_sominet, ENetworkCond_SocketRemoveFailed, OF_error, ec.message().c_str());
    }
    return EC_Normal;
}

void Socket::setTCPBufferLength(DcmNativeSocketType sock, int bufLen)
{
    if (bufLen > 0)
    {
#if defined(SO_SNDBUF) && defined(SO_RCVBUF)
        (void) setsockopt(sock, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<char*>(&bufLen), sizeof(bufLen));
        (void) setsockopt(sock, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<char*>(&bufLen), sizeof(bufLen));
#endif
    }
}

/* At least Solaris doesn't define this */
#ifndef INADDR_NONE
#define INADDR_NONE 0xffffffff
#endif

/* platform independent definition of EINTR */
enum
{
#ifdef HAVE_WINSOCK_H
    DCMNET_EINTR = WSAEINTR
#else
    DCMNET_EINTR = EINTR
#endif
};

OFCondition Socket::bind(const somi::net::Address& net_addr, OFSockAddr& sock_addr)
{
    switch (net_addr.scheme().typeof())
    {
        case somi::net::Scheme::Type::unix:
        case somi::net::Scheme::Type::file:
            return makeOFCondition(OFM_sominet,
                ENetworkCond_InvalidAddress,
                OF_error,
                ("Illegal network address parameter: " + net_addr.toString()).c_str());
        default:
            break;
    }

    sock_addr.clear();

    if (!net_addr.host().defined())
    {
        // для неопределённого имени используем IPV6 что позволяет
        // использовать как IPv4 так и IPv6 (dual-stack socket)
        sock_addr.setFamily(AF_INET6);
        sock_addr.getSockaddr_in6()->sin6_addr = in6addr_any;
    }
    else
    {
        std::string node = net_addr.host().tcp_hostname();

        /*
         * At least officially, gethostbyname will not accept an IP address on many
         * operating systems (e.g. Windows or FreeBSD), so we need to explicitly
         * handle the IP address case.
         */
        unsigned long addr = inet_addr(node.c_str());
        if (addr != INADDR_NONE)
        {
            // it is an IPv4 address
            sock_addr.setFamily(AF_INET);
            struct sockaddr_in* sa = sock_addr.getSockaddr_in();
            sa->sin_addr.s_addr = static_cast<in_addr_t>(addr);
        }
        else
        {
            int family = net_addr.host().typeof() == somi::net::Host::Type::ipv6 ? AF_INET6 : AF_INET;
            // family = AF_UNSPEC;  // use DNS lookup to determine protocol

            // must be a host name or an IPv6 address
            OFStandard::getAddressByHostname(node.c_str(), family, sock_addr);
            if (sock_addr.getFamily() == 0)
            {
                return makeDcmnetCondition(
                    DULC_UNKNOWNHOST, OF_error, ("Attempt to bind socket to unknown host: " + node).c_str());
            }
        }
    }

    int iPort = net_addr.tcp_port();

    if (iPort >= 0)
    {
        sock_addr.setPort(OFstatic_cast(unsigned short, htons(OFstatic_cast(unsigned short, iPort))));
    }

    return EC_Normal;
}

OFCondition Socket::connect(const somi::net::Address& calling,
    const somi::net::Address& called,
    unsigned int connectTimeout,
    std::function<bool(unsigned long)> canContinue,
    int& connectSocketDomain,
    DcmNativeSocketType& connectSock)
{
    bool is_unix_socket = called.scheme().typeof() == somi::net::Scheme::Type::unix;

    connectSock = DCMNET_INVALID_SOCKET;

    if (!called.defined())
        return makeOFCondition(
            OFM_sominet, ENetworkCond_InvalidAddress, OF_error, ("Illegal service parameter: " + called.toString()).c_str());

    if (connectTimeout <= 0)
        connectTimeout = 60;

    int rc;

    if (!is_unix_socket)
    {
        OFSockAddr client, server;

        OFCondition cond;

        cond = somi::net::Socket::bind(calling, client);
        if (cond.bad())
            return cond;

        cond = somi::net::Socket::bind(called, server);
        if (cond.bad())
            return cond;

            // Create socket and prevent leakage of the open socket to processes called with exec()
            // by using SOCK_CLOEXEC (where available) or FD_CLOEXEC (POSIX.1-2008)
#ifdef SOCK_CLOEXEC
        connectSock = socket(server.getFamily(), SOCK_STREAM | SOCK_CLOEXEC, 0);
#elif defined(FD_CLOEXEC)
        connectSock = socket(server.getFamily(), SOCK_STREAM, 0);
        if (connectSock >= 0)
        {
            int flags = fcntl(s, F_GETFD, 0);
            fcntl(s, F_SETFD, FD_CLOEXEC | flags);
        }
#else
        connectSock = socket(server.getFamily(), SOCK_STREAM, 0);
#endif

#ifdef _WIN32
        if (connectSock == INVALID_SOCKET)
#else
        if (connectSock < 0)
#endif
        {
            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }

        // switch socket to non-blocking mode
        setBlockingMode(connectSock, false);

        if (calling.host().defined() && ::bind(connectSock, client.getSockaddr(), client.size()))
        {
            std::string msg = std::string("TCP Socket Binding Error: ") + strerror(errno) + ", " + calling.toString();
            somi::net::Socket::close(connectSock);
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }

        connectSocketDomain = server.getFamily();

        // connect will return immediately
        do
        {
            rc = ::connect(connectSock, server.getSockaddr(), server.size());
        } while (rc == -1 && OFStandard::getLastNetworkErrorCode().value() == DCMNET_EINTR);
    }
    else
    {
        connectSocketDomain = AF_UNIX;
#ifdef SOCK_CLOEXEC
        // NS-SOMI, prevent socket leaking to forked apps
        connectSock = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
#else
        connectSock = socket(AF_UNIX, SOCK_STREAM, 0);
#endif
#ifdef _WIN32
        if (connectSock == INVALID_SOCKET)
#else
        if (connectSock < 0)
#endif
        {
            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }

        // switch socket to non-blocking mode
        setBlockingMode(connectSock, false);

        struct sockaddr_un addr;
        memset(&addr, 0, sizeof(struct sockaddr_un));
        addr.sun_family = AF_UNIX;
        strncpy(addr.sun_path, called.host().toString().c_str(), sizeof(addr.sun_path) - 1);

        // connect will return immediately
        do
        {
            rc = ::connect(connectSock, reinterpret_cast<const struct sockaddr*>(&addr), sizeof(struct sockaddr_un));
        } while (rc == -1 && OFStandard::getLastNetworkErrorCode().value() == DCMNET_EINTR);
    }

#ifdef HAVE_WINSOCK_H
    if (rc == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK)
#else
    if (rc < 0 && errno == EINPROGRESS)
#endif
    {
#ifndef HAVE_POLL_H
        // we're in non-blocking mode. Prepare to wait for timeout.
        fd_set fdSet;
        FD_ZERO(&fdSet);
#ifdef __MINGW32__
        // on MinGW, FD_SET expects an unsigned first argument
        FD_SET((unsigned int) connectSock, &fdSet);
#else
        FD_SET(connectSock, &fdSet);
#endif /* __MINGW32__ */
#endif /* HAVE_POLL_H */

        uint64_t start_time = getUpTimeSeconds();
        uint64_t connect_uptime = 0;

        struct timeval timeout;

        while (connect_uptime <= static_cast<uint64_t>(connectTimeout))
        {
            timeout.tv_sec = 1;
            timeout.tv_usec = 0;

            do
            {
#ifdef HAVE_POLL_H
                struct pollfd pfd[] = { { connectSock, POLLOUT, 0 } };
                rc = poll(pfd, 1, static_cast<int>(timeout.tv_sec * 1000 + (timeout.tv_usec / 1000)));
#else
                // the typecast is safe because Windows ignores the first select() parameter anyway
                rc = select(OFstatic_cast(int, connectSock + 1), NULL, &fdSet, NULL, &timeout);
#endif
            } while (rc == -1 && OFStandard::getLastNetworkErrorCode().value() == DCMNET_EINTR);

            connect_uptime = getUpTimeSeconds() - start_time;

            if (rc != 0 || (canContinue && !canContinue(connect_uptime)))
                break;
        }

        if (rc == 0)
        {
            // timeout reached, bail out with error return code
            somi::net::Socket::close(connectSock, true);
            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            msg += " (Timeout)";
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }
#ifndef HAVE_WINSOCK_H
        else if (rc > 0)
        {
            // select reports that our connection request has proceeded.
            // This could either mean success or an asynchronous error condition.
            // use getsockopt to check the socket status.
            int socketError = 0;
            socklen_t socketErrorLen = sizeof(socketError);

            // Solaris 2.5.1 expects a char * as argument 4 of getsockopt. Most other
            // platforms expect void *, so casting to a char * should be safe.
            getsockopt(connectSock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&socketError), &socketErrorLen);
            if (socketError)
            {
                // asynchronous error on our socket, bail out.
                somi::net::Socket::close(connectSock, true);
                char buf[256];
                std::string msg = "TCP Initialization Error: ";
                msg += OFStandard::strerror(socketError, buf, sizeof(buf));
                return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
            }
        }
#endif
    }

    if (rc < 0)
    {
        // an error other than timeout in non-blocking mode has occurred,
        // either in connect() or in select().
        somi::net::Socket::close(connectSock, true);
        std::string msg = "TCP Initialization Error: ";
        msg += OFStandard::getLastNetworkErrorCode().message();
        return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
    }
    else
    {
        // success - we've opened a TCP transport connection

        struct linger sockarg;

        sockarg.l_onoff = 0;
        sockarg.l_linger = 0;

        if (setsockopt(connectSock, SOL_SOCKET, SO_LINGER, reinterpret_cast<char*>(&sockarg), static_cast<int>(sizeof(sockarg)))
            < 0)
        {
            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            somi::net::Socket::close(connectSock, true);
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }

        if (!is_unix_socket)
        {
            // disable NAGLE
            int tcpNoDelay = 1;

            if (setsockopt(connectSock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char*>(&tcpNoDelay), sizeof(tcpNoDelay)) < 0)
            {
                std::string msg = "TCP Initialization Error: ";
                msg += OFStandard::getLastNetworkErrorCode().message();
                somi::net::Socket::close(connectSock, true);
                return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
            }
        }
        return EC_Normal;
    }
}

OFCondition Socket::listen(const somi::net::Address& addr,
    unsigned int listenbacklog,
    somi::net::Address& assignedAddr,
    int& listenSocketDomain,
    DcmNativeSocketType& listenSocket)
{
    struct linger sockarg;

#ifdef _WIN32
    listenSocket = INVALID_SOCKET;
#else
    listenSocket = -1;
#endif

    assignedAddr = addr;

    // use bind address as a path to unix domain socket
    bool is_unix_socket = addr.scheme().typeof() == somi::net::Scheme::Type::unix;

    (void) memset(&sockarg, 0, sizeof(sockarg));

    // Create listen socket
    if (!is_unix_socket)
    {
        OFSockAddr server;
        OFCondition cond = somi::net::Socket::bind(addr, server);
        if (cond.bad())
            return cond;

        listenSocketDomain = server.getFamily();

        // Create socket and prevent leakage of the open socket to processes called with exec()
        // by using SOCK_CLOEXEC (where available) or FD_CLOEXEC (POSIX.1-2008)
#ifdef SOCK_CLOEXEC
        listenSocket = socket(listenSocketDomain, SOCK_STREAM | SOCK_CLOEXEC, 0);
#elif defined(FD_CLOEXEC)
        listenSocket = socket(listenSocketDomain, SOCK_STREAM, 0);
#endif
        if (listenSocket >= 0)
        {
            int flags = fcntl(listenSocket, F_GETFD, 0);
            fcntl(listenSocket, F_SETFD, FD_CLOEXEC | flags);
        }

#ifdef _WIN32
        if (listenSocket == INVALID_SOCKET)
#else
        if (listenSocket < 0)
#endif
        {
            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }

        int opt = 1;
#ifdef _WIN32
        if (setsockopt(listenSocket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<char*>(&opt), sizeof(opt)) < 0)
#else
        if (setsockopt(listenSocket, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, reinterpret_cast<char*>(&opt), sizeof(opt)) < 0)
#endif
        {
            somi::net::Socket::close(listenSocket, false);

            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }

        if (listenSocketDomain == AF_INET6)
        {
            // разрешаем dual-stack socket
            opt = 0;
            setsockopt(listenSocket, IPPROTO_IPV6, IPV6_V6ONLY, &opt, sizeof(opt));
        }

        int bind_rc = ::bind(listenSocket, server.getSockaddr(), server.size());
        if (bind_rc)
        {
            somi::net::Socket::close(listenSocket, false);

            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }

        /* Find out assigned address and port number*/
        if (listenSocketDomain == AF_INET6)
        {
            struct sockaddr_in6 sin6;
            socklen_t sl = sizeof(sin6);
            if (getsockname(listenSocket, reinterpret_cast<struct sockaddr*>(&sin6), &sl) == 0)
            {
                // нужно проверять на возможность dual-stack привязки
                if (sin6.sin6_family == AF_INET6)
                {
                    char sock_ip[INET6_ADDRSTRLEN];
                    if (inet_ntop(AF_INET6, &(sin6.sin6_addr), sock_ip, sizeof(sock_ip)))
                        assignedAddr.host(somi::net::Host(std::string("[") + sock_ip + "]"));

                    assignedAddr.port(ntohs(sin6.sin6_port));
                }
                else
                {
                    struct sockaddr_in* sin = reinterpret_cast<struct sockaddr_in*>(&sin6);

                    char sock_ip[INET_ADDRSTRLEN];
                    if (inet_ntop(AF_INET, &(sin->sin_addr), sock_ip, sizeof(sock_ip)))
                        assignedAddr.host(somi::net::Host(sock_ip));

                    assignedAddr.port(ntohs(sin->sin_port));
                }
            }
        }
        else
        {
            struct sockaddr_in sin;
            socklen_t sl = sizeof(sin);
            if (getsockname(listenSocket, reinterpret_cast<struct sockaddr*>(&sin), &sl) == 0)
            {
                char sock_ip[INET_ADDRSTRLEN];
                if (inet_ntop(AF_INET, &(sin.sin_addr), sock_ip, sizeof(sock_ip)))
                    assignedAddr.host(somi::net::Host(sock_ip));

                assignedAddr.port(ntohs(sin.sin_port));
            }
        }

        sockarg.l_onoff = 0;
        if (setsockopt(listenSocket, SOL_SOCKET, SO_LINGER, reinterpret_cast<char*>(&sockarg), sizeof(sockarg)) < 0)
        {
            somi::net::Socket::close(listenSocket, false);

            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }
    }
    else
    {
        struct sockaddr_un server;

        /* Create socket for Internet type communication */
        /* save it but we don't need port for UDS */
#ifdef SOCK_CLOEXEC
        // NS-SOMI, prevent socket leaking to forked apps
        listenSocket = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
#else
        listenSocket = socket(AF_UNIX, SOCK_STREAM, 0);
#endif

        listenSocketDomain = AF_UNIX;

#ifdef _WIN32
        if (listenSocket == INVALID_SOCKET)
#else
        if (listenSocket < 0)
#endif
        {
            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }

        /* Name socket using wildcards */
        server.sun_family = AF_UNIX;
        std::string bindto = addr.host().toString();
        strncpy(server.sun_path, bindto.c_str(), sizeof(server.sun_path) - 1);

        // удаляем файл сокета если он существует
        remove_socket(server);

        mode_t old_mask = umask(0007);
        if (::bind(listenSocket, reinterpret_cast<struct sockaddr*>(&server), sizeof(server)))
        {
            umask(old_mask);
            somi::net::Socket::close(listenSocket, false);

            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }
        umask(old_mask);
        sockarg.l_onoff = 0;
        if (setsockopt(listenSocket, SOL_SOCKET, SO_LINGER, reinterpret_cast<char*>(&sockarg), sizeof(sockarg)) < 0)
        {
            somi::net::Socket::close(listenSocket, false);

            std::string msg = "TCP Initialization Error: ";
            msg += OFStandard::getLastNetworkErrorCode().message();
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
        }
    }
    /* Listen on the socket */
    if (::listen(listenSocket, static_cast<int>(listenbacklog)) < 0)
    {
        somi::net::Socket::close(listenSocket, false);

        std::string msg = "TCP Initialization Error: ";
        msg += OFStandard::getLastNetworkErrorCode().message();
        return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, msg.c_str());
    }

    return EC_Normal;
}

OFCondition Socket::accept(int listenSocketDomain,
    DcmNativeSocketType listenSocket,
    unsigned int timeout,
    somi::net::Address& sock_addr,
    DcmNativeSocketType& client_sock,
    somi::net::Address& client_addr)
{
#ifndef HAVE_POLL_H
    fd_set fdset;
#endif
    struct timeval timeout_val;
    socklen_t len;
    int nfound, connected;
    struct sockaddr_storage from;
    struct linger sockarg;

    (void) memset(&from, 0, sizeof(from));
    (void) memset(&sockarg, 0, sizeof(sockarg));

#ifdef _WIN32
    SOCKET sock;
#else
    int sock;
#endif
    connected = 0;
#ifdef HAVE_POLL_H
    struct pollfd pfd[] = { { listenSocket, POLLIN, 0 } };
#else
    FD_ZERO(&fdset);
#ifdef __MINGW32__
    // on MinGW, FD_SET expects an unsigned first argument
    FD_SET((unsigned int) listenSocket, &fdset);
#else
    FD_SET(listenSocket, &fdset);
#endif /* __MINGW32__ */
#endif /* HAVE_POLL_H */

    timeout_val.tv_sec = timeout;
    timeout_val.tv_usec = 0;

#ifdef HAVE_POLL_H
    nfound = poll(pfd, 1, static_cast<int>(timeout_val.tv_sec * 1000 + (timeout_val.tv_usec / 1000)));
#else
    // On Win32, it is safe to cast the first parameter to int
    // because Windows ignores this parameter anyway.
    nfound = select(OFstatic_cast(int, listenSocket + 1, &fdset, NULL, NULL, &timeout_val);
#endif /* HAVE_POLL_H*/

    if (nfound > 0)
    {
#ifdef HAVE_POLL_H
        if (pfd[0].revents & POLLIN)
            connected++;
#else
        if (FD_ISSET(listenSocket, &fdset))
            connected++;
#endif
    }
    if (!connected)
        return EC_SOMI_NET_NoIncomingRequests;

    len = sizeof(from);
    do
    {
        sock = ::accept(listenSocket, OFreinterpret_cast(struct sockaddr*, &from), &len);
#ifdef _WIN32
    } while (sock == INVALID_SOCKET && WSAGetLastError() == WSAEINTR);
    if (sock == INVALID_SOCKET)
#else
    } while (sock == -1 && errno == EINTR);
    if (sock < 0)
#endif
    {
        std::stringstream stream;
        stream << "TCP Initialization Error: " << OFStandard::getLastNetworkErrorCode().message()
               << ", accept failed on socket " << sock;
        return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, stream.str().c_str());
    }

    // switch socket to non-blocking mode
    setBlockingMode(sock, false);

#ifdef FD_CLOEXEC
    // prevent socket leakage to child programs executed with exec()
    int flags = fcntl(sock, F_GETFD, 0);
    fcntl(sock, F_SETFD, FD_CLOEXEC | flags);
#endif

    sockarg.l_onoff = 0;
    if (setsockopt(sock, SOL_SOCKET, SO_LINGER, reinterpret_cast<char*>(&sockarg), sizeof(sockarg)) < 0)
    {
        std::stringstream stream;
        stream << "TCP Initialization Error: " << OFStandard::getLastNetworkErrorCode().message()
               << ", setsockopt failed on socket " << sock;
        return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, stream.str().c_str());
    }

    if (listenSocketDomain != AF_UNIX)
    {
        int tcpNoDelay = 1;  // disable
        if (setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char*>(&tcpNoDelay), sizeof(tcpNoDelay)) < 0)
        {
            std::stringstream stream;
            stream << "TCP Initialization Error: " << OFStandard::getLastNetworkErrorCode().message()
                   << ", setsockopt failed on socket " << sock;
            return makeDcmnetCondition(DULC_TCPINITERROR, OF_error, stream.str().c_str());
        }
    }
    client_sock = sock;

    if (listenSocketDomain != AF_UNIX)
    {
        char host[NI_MAXHOST];  // buffer for numerical IP address in text form
        char serv[NI_MAXSERV];  // buffer for port number in text form
        if (getnameinfo(reinterpret_cast<struct sockaddr*>(&from),
                len,
                host,
                sizeof(host),
                serv,
                sizeof(serv),
                NI_NUMERICHOST | NI_NUMERICSERV)
            == 0)
        {
            if (strncmp(host, "::ffff:", 7) == 0)
            {
                // гибридный адрес IPv4/IPv6,
                client_addr = somi::net::Address(somi::net::Scheme(somi::net::Scheme::Type::tcp),
                    somi::net::Host("[" + std::string{ host } + "]"),
                    somi::net::Port(serv).ephemeral(true),
                    somi::net::Path());
            }
            else
            {
                client_addr = somi::net::Address(somi::net::Scheme(somi::net::Scheme::Type::tcp),
                    somi::net::Host(host),
                    somi::net::Port(serv).ephemeral(true),
                    somi::net::Path());
            }
        }
    }
    else
    {
        client_addr = somi::net::Address(
            somi::net::Scheme(somi::net::Scheme::Type::unix), somi::net::Host(), somi::net::Port(), somi::net::Path());
    }

    /* Find out assigned address and port number */
    switch (listenSocketDomain)
    {
        case AF_INET6:
        {
            struct sockaddr_in6 sin6;
            socklen_t sl = sizeof(sin6);
            if (getsockname(listenSocket, reinterpret_cast<struct sockaddr*>(&sin6), &sl) == 0)
            {
                char sock_ip[INET6_ADDRSTRLEN];
                if (inet_ntop(AF_INET6, &(sin6.sin6_addr), sock_ip, sizeof(sock_ip)))
                    sock_addr.host(somi::net::Host(std::string("[") + sock_ip + "]"));
                sock_addr.port(ntohs(sin6.sin6_port));
            }
        }
        break;
        case AF_INET:
        {
            struct sockaddr_in sin;
            socklen_t sl = sizeof(sin);
            if (getsockname(listenSocket, reinterpret_cast<struct sockaddr*>(&sin), &sl) == 0)
            {
                char sock_ip[INET_ADDRSTRLEN];
                if (inet_ntop(AF_INET, &(sin.sin_addr), sock_ip, sizeof(sock_ip)))
                    sock_addr.host(somi::net::Host(sock_ip));
                sock_addr.port(ntohs(sin.sin_port));
            }
        }
        break;
        default:
            break;
    }

    return EC_Normal;
}

void Socket::setBlockingMode(DcmNativeSocketType sock, bool blockingEnabled)
{
#ifdef HAVE_WINSOCK_H
    u_long arg = blockingEnabled ? 0 : 1;
#else
    int flags = 0;
#endif

#ifdef HAVE_WINSOCK_H
    ioctlsocket(sock, FIONBIO, reinterpret_cast<u_long FAR*>(&arg));
#else
    flags = fcntl(sock, F_GETFL, 0);
    if (blockingEnabled)
        flags &= ~O_NONBLOCK;
    else
        flags |= O_NONBLOCK;
    fcntl(sock, F_SETFL, flags);
#endif
}

void Socket::close(DcmNativeSocketType& sock, bool bShutdown)
{
#ifdef _WIN32
    if (sock == INVALID_SOCKET)
#else
    if (sock < 0)
#endif
        return;

    if (bShutdown)
        (void) ::shutdown(sock, 1 /* SD_SEND */);
#ifdef HAVE_WINSOCK_H
    (void) ::closesocket(sock);
    sock = INVALID_SOCKET;
#else
    (void) ::close(sock);
    sock = -1;
#endif
}

}
}
