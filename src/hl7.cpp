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

#include <somi/globals.h>
#include <somi/hl7service.h>
#include <somi/hl7.h>
#include <somi/hl7acl.h>
#include <somi/hl7remote.h>
#include <somi/hl7routes.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <dcmtk/dcmnet/dul.h>
#include <dcmtk/ofstd/ofglobal.h>
#include <stddef.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/net/session.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/hl7acltable.h>
#include <somi/properties/hl7remotetable.h>
#include <somi/properties/hl7routetable.h>
#include <somi/properties/hl7servicetable.h>
#include <somi/properties/scalars.h>
#include <functional>
#include <string>

SomiHL7::SomiHL7()
: SomiLogger(getLogStorageFactory(), SOMI_HL7MANAGER_LOG)
, m_hl7_services(nullptr)
, m_hl7_acl(nullptr)
, m_hl7_remotes(nullptr)
, m_hl7_routes(nullptr)
, m_opened(false)
{
}

SomiHL7::~SomiHL7()
{
    close();
}

bool SomiHL7::open(void)
{
    if (m_opened)
        return false;

    _somiLOG_INFO("GetHostByAddr disabled");
    dcmDisableGethostbyaddr.set(true);

    m_hl7_services = new SomiHl7ServiceManager(getPropertiesManager()->persistence().get_hl7ServiceTable());
    m_hl7_services->open();
    _somiLOG_INFO("HL7 Service manager started");

    m_hl7_acl = new SomiHL7ACLManager(getPropertiesManager()->persistence().get_hl7ACLTable());
    m_hl7_acl->open();
    _somiLOG_INFO("HL7 ACL manager started");

    m_hl7_remotes = new SomiHL7RemoteManager(getPropertiesManager()->persistence().get_hl7RemoteTable());
    m_hl7_remotes->open();
    _somiLOG_INFO("HL7 Remote devices manager started");

    m_hl7_routes = new SomiHL7RouteManager(getPropertiesManager()->persistence().get_hl7RouteTable());
    m_hl7_routes->open();
    _somiLOG_INFO("HL7 Routing manager started");

    m_opened = true;

    return true;
}

void SomiHL7::close()
{
    if (!m_opened)
        return;

    if (m_hl7_services)
    {
        _somiLOG_INFO("Stopping HL7 Service manager...");
        delete m_hl7_services;
        m_hl7_services = NULL;
    }

    if (m_hl7_acl)
    {
        _somiLOG_INFO("Stopping HL7 ACL manager...");
        delete m_hl7_acl;
        m_hl7_acl = NULL;
    }

    if (m_hl7_remotes)
    {
        _somiLOG_INFO("Stopping HL7 Remote devices manager...");
        delete m_hl7_remotes;
        m_hl7_remotes = NULL;
    }

    if (m_hl7_routes)
    {
        _somiLOG_INFO("Stopping HL7 Routing manager...");
        delete m_hl7_routes;
        m_hl7_routes = NULL;
    }

    m_opened = false;
}

SomiHl7ServiceManager* SomiHL7::getHL7ServiceManager()
{
    return m_hl7_services;
}

SomiHL7ACLManager* SomiHL7::getHL7ACLManager()
{
    return m_hl7_acl;
}

SomiHL7RemoteManager* SomiHL7::getHL7RemoteManager()
{
    return m_hl7_remotes;
}

SomiHL7RouteManager* SomiHL7::getHL7RouteManager()
{
    return m_hl7_routes;
}

unsigned int SomiHL7::get_hl7DefaultTimeout(void) const
{
    return getPropertiesManager()->persistence().get_hl7DefaultTimeout().get().hl7DefaultTimeout;
}

unsigned int SomiHL7::getTimeout(unsigned int value) const
{
    unsigned int timeout = value > 0 ? value : get_hl7DefaultTimeout();

    if (timeout > getTimeoutUpperLimit())
        timeout = 0;

    if (timeout == 0)
        timeout = 60;

    return timeout;
}

std::string SomiHL7::get_hl7DefaultRemoteCharacterSet() const
{
    return getPropertiesManager()->persistence().get_hl7DefaultRemoteCharacterSet().get().hl7DefaultRemoteCharacterSet;
}

std::string SomiHL7::get_hl7DefaultRemotePreferredCharacterSet() const
{
    return getPropertiesManager()
        ->persistence()
        .get_hl7DefaultRemotePreferredCharacterSet()
        .get()
        .hl7DefaultRemotePreferredCharacterSet;
}

std::string SomiHL7::get_hl7DefaultServicePreferredCharacterSet() const
{
    return getPropertiesManager()
        ->persistence()
        .get_hl7DefaultServicePreferredCharacterSet()
        .get()
        .hl7DefaultServicePreferredCharacterSet;
}

void SomiHL7::update_hl7MessagesReceived(unsigned int value)
{
    if (value)
        getPropertiesManager()->persistence().get_hl7MessagesReceived().set(
            [&value](auto& scalar) -> bool
            {
                scalar.hl7MessagesReceived += value;
                return true;
            });
}

void SomiHL7::enableServices([[maybe_unused]] bool value)
{
#if 0
    if (m_hl7_services)
        m_hl7_services->enableService(value);
#endif
}

std::string SomiHL7::getDefaultCharacterSet(const somi::net::HL7Session& session)
{
    std::string characterSet;

    // 1. Attempt to get a record of a remote device
    if (getHL7RemoteManager()->findEntry(session.callingAddress(),
            [&characterSet]([[maybe_unused]] const auto& entry_index, const auto& entry)
            {
                characterSet = entry.defaultCharacterSet;
            }))
    {
        if (!characterSet.empty())
            return characterSet;
    }

    // 2. Attempt to get a local service record
    if (getHL7ServiceManager()->findEntry(session.calledAddress(),
            [&characterSet]([[maybe_unused]] const auto& entry_index, const auto& entry)
            {
                characterSet = entry.defaultCharacterSet;
            }))
    {
        if (!characterSet.empty())
            return characterSet;
    }

    // 3. Check the global setting of hl7DefaultRemoteCharacterSet
    characterSet = get_hl7DefaultRemoteCharacterSet();  // Using the global setting

    // 4. If nothing is found
    return characterSet;
}
