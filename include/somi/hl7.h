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

#ifndef SOMI_HL7_H
#define SOMI_HL7_H

#include <somi/net/session.h>
#include <somi/net/statistic.h>
#include <somi/logfactory.h>

class SomiHl7ServiceManager;
class SomiHL7ACLManager;
class SomiHL7RemoteManager;
class SomiHL7RouteManager;

class SomiHL7 : public SomiLogger, public somi::net::Statistic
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
