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
    SocketAcceptor(int acceptTimeout, int transferTimeout, unsigned int backlog);

    ~SocketAcceptor() override;

    OFCondition accept(const somi::net::Address& listenAddr,
        std::function<bool(unsigned long)> canContinue,
        std::function<void(const somi::net::Address& listen_addr, const somi::net::Address& socket_addr)> onListen,
        std::function<bool(
            const somi::net::Address& calling, const somi::net::Address& called, std::unique_ptr<Connection> con)> onAccept)
        override;

    void transferTimeout(int transferTimeout) override;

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
        int transferTimeout,
        std::unique_ptr<somi::net::Connection>& con) const;

private:
    int m_acceptTimeout;
    std::atomic<int> m_transferTimeout;
    unsigned int m_backlog;
};

}
}
#endif  /// NSSOMI_NETWORK_REQUEST_SOCKET_ACCEPTOR_H