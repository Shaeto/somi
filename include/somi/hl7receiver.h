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

#ifndef NSSOMI_HL7_REQUEST_RECEIVER_H
#define NSSOMI_HL7_REQUEST_RECEIVER_H

#include <somi/logfactory.h>
#include <somi/net/sock/worker.h>
#include <somi/properties/hl7servicetable.h>
#include <somi/parallel/worker.h>
#include <memory>
#include <string>

namespace somi
{
namespace net {
class SocketAcceptManager;
}  // namespace net

namespace hl7
{

// обеспечивает приём входящих сетевых запросов HL7
class RequestReceiver : public somi::parallel::worker, public SomiLogger
{
public:
    RequestReceiver(unsigned int max_listeners);

    ~RequestReceiver() override;

    bool isServiceActive(const somi::props::Hl7ServiceTable::index_type& index) const;

    bool isServiceExists(const somi::props::Hl7ServiceTable::index_type& index) const;

    std::string getServiceStatus(const somi::props::Hl7ServiceTable::index_type& index) const;

protected:
    void open();

    void close();

private:
    bool m_opened;

    unsigned int m_max_listeners;

    std::unique_ptr<somi::net::SocketAcceptManager> m_acceptor;


    void workBegin() override final;

    void run() override final;

    void workDone() override final;
};

}
}
#endif  /// NSSOMI_HL7_REQUEST_RECEIVER_H