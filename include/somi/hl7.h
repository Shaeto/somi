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

#ifndef SOMI_HL7_H
#define SOMI_HL7_H

#include <somi/net/session.h>
#include <somi/statistics.h>
#include <somi/logfactory.h>

class SomiHl7ServiceManager;
class SomiHL7ACLManager;
class SomiHL7RemoteManager;
class SomiHL7RouteManager;

class SomiHL7 : public SomiLogger, public SomiNetworkStatistics
{
public:
    SomiHL7();
    ~SomiHL7() override;

    bool open(void);
    void close(void);

    SomiHl7ServiceManager* getHL7ServiceManager();
    SomiHL7ACLManager* getHL7ACLManager();
    SomiHL7RemoteManager* getHL7RemoteManager();
    SomiHL7RouteManager* getHL7RouteManager();

    void enableServices(bool value);

    unsigned int get_hl7DefaultTimeout(void) const;

    unsigned int getTimeout(unsigned int value) const;

    void update_hl7MessagesReceived(unsigned int value);

    std::string get_hl7DefaultRemoteCharacterSet() const;

    std::string get_hl7DefaultRemotePreferredCharacterSet() const;

    std::string get_hl7DefaultServicePreferredCharacterSet() const;

    std::string getDefaultCharacterSet(const somi::net::HL7Session& session);

protected:
    SomiHl7ServiceManager* m_hl7_services;
    SomiHL7ACLManager* m_hl7_acl;
    SomiHL7RemoteManager* m_hl7_remotes;
    SomiHL7RouteManager* m_hl7_routes;

private:
    bool m_opened;
};

#endif
