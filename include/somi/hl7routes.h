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