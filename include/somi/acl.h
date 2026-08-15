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

#ifndef NSSOMI_DICOM_ACL_H
#define NSSOMI_DICOM_ACL_H

#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/aeacltable.h>

class SomiAeACLManager : public somi::TableManager<somi::props::AeACLTable>, public SomiLogger
{
public:
    SomiAeACLManager(somi::props::AeACLTable& table);

    ~SomiAeACLManager() override;

    bool open();

    bool findEntry(const somi::net::Address& remoteAddress,
        bool remoteIsKnown,
        const somi::net::Address& localAddress,
        bool localIsKnown,
        std::function<void(const index_type& index, const entry_type& entry)> reader) const;
};

#endif /* NSSOMI_DICOM_ACL_H */
