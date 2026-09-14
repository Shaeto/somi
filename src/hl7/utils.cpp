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

#include <somi/hl7/utils.h>
#include <somi/utils/strutil.h>
#include <inttypes.h>
#include <ctime>
// #include <format>

namespace somi
{

namespace hl7
{

std::string Utils::makeMessageControlID(uint64_t id)
{
    // return std::format("{:010}{:010}", std::time(0), id);

    std::string msgid;
    return somi::strutil::format(msgid, 32, "%010lld%010" PRIu64, static_cast<long long>(std::time(0)), id);
}

}
}
