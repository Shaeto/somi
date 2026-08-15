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

#ifndef NSSOMI_HL7_ACL_H
#define NSSOMI_HL7_ACL_H

#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/hl7acltable.h>

class SomiHL7ACLManager : public somi::TableManager<somi::props::Hl7ACLTable>, public SomiLogger
{
public:
    SomiHL7ACLManager(somi::props::Hl7ACLTable& table);

    ~SomiHL7ACLManager() override;

    bool open();

    bool findEntry(const somi::net::Address& remoteAddress,
        bool remoteIsKnown,
        const somi::net::Address& localAddress,
        bool localIsKnown,
        std::function<void(const index_type& index, const entry_type& entry)> reader) const;
};

#endif /* NSSOMI_HL7_ACL_H */