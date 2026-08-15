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