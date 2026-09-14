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

#ifndef NSSOMI_HL7_ROUTING_RULES_H
#define NSSOMI_HL7_ROUTING_RULES_H

#include <somi/net/address.h>
#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/hl7routetable.h>

class SomiHL7RouteManager : public somi::TableManager<somi::props::Hl7RouteTable>, public SomiLogger
{
public:
    SomiHL7RouteManager(somi::props::Hl7RouteTable& table);
    ~SomiHL7RouteManager() override;

    bool open();
};

#endif  // NSSOMI_HL7_ROUTING_RULES_H