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
