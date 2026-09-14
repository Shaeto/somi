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

#ifndef NSSOMI_NETWORK_UTILS_H
#define NSSOMI_NETWORK_UTILS_H

#include <somi/net/address.h>

#include <dcmtk/ofstd/ofcond.h>

namespace somi
{

namespace net
{

class Utils
{
public:
    Utils()
    {
    }

    static OFCondition resolveIPToHostName(const somi::net::Address& source_addr, somi::net::Address& resolved_addr);
};

}
}
#endif /// NSSOMI_NETWORK_UTILS_H