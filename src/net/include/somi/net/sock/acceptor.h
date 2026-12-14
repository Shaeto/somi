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

#ifndef NSSOMI_NETWORK_REQUEST_SOCKET_ACCEPTOR_H
#define NSSOMI_NETWORK_REQUEST_SOCKET_ACCEPTOR_H

#include <somi/net/acceptor.h>
#include <somi/net/tcp/connection.h>

#include <dcmtk/dcmnet/dntypes.h>  // DcmNativeSocketType

#include <atomic>

namespace somi
{

namespace net
{

class SocketAcceptor : public Acceptor
{
public:
    SocketAcceptor(unsigned int acceptTimeout, unsigned int transferTimeout, unsigned int backlog);

    ~SocketAcceptor() override;

    OFCondition accept(const somi::net::Address& listenAddr,
        std::function<bool(unsigned long)> canContinue,
        std::function<void(const somi::net::Address& listen_addr, const somi::net::Address& socket_addr)> onListen,
        std::function<bool(
            const somi::net::Address& calling, const somi::net::Address& called, std::unique_ptr<Connection> con)> onAccept)
        override;

    void transferTimeout(unsigned int transferTimeout) override;

protected:
    /** метод создания экземпляра класса somi::net::Connection по сокету
     * @param calling - сетевой адрес вызывающего клиента
     * @param calling - сетевой адрес вызванного приёмника
     * @param socket_addr - сетевой адрес присвоенный сокету приёмника
     * @param sock - значение дескриптора сокета
     * @param transferTimeout - рекомендуемое значение таймаута создаваемого соединения
     *   внимание - transferTimeout может быть принимать значения 0..X, если 0 то следует
     *   взять какое то значение приложения по умолчанию
     * @param[out] con - хранилище для указателя на созданный экземпляр соединения
     * @return EC_Normal если успех, иначе код ошибки
     */
    virtual OFCondition createConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        const somi::net::Address& socket_addr,
        DcmNativeSocketType sock,
        unsigned int transferTimeout,
        std::unique_ptr<somi::net::Connection>& con) const;

private:
    unsigned int m_acceptTimeout;
    std::atomic<unsigned int> m_transferTimeout;
    unsigned int m_backlog;
};

}
}
#endif  /// NSSOMI_NETWORK_REQUEST_SOCKET_ACCEPTOR_H