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

#ifndef NSSOMI_INTERFACES_AUTOMATION_H
#define NSSOMI_INTERFACES_AUTOMATION_H

#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>

#include <somi/dataobj.h>

#include <string>
#include <string_view>

namespace somi
{
namespace automation
{

struct DelayedParams
{
    int filterId = 0;
    std::string actionId;
    int delay = 0;
    std::string filterName;
    std::string filterRefUid;
};

class IAutomator
{
public:
    virtual ~IAutomator() {}

    virtual OFCondition eventOutDicomObject(const somi::net::Address& caller,
        const somi::net::Address& callee,
        std::unique_ptr<somi::data::object>& dataset,
        const SomiLogger* logger)
        = 0;
};

}
}
#endif  /// NSSOMI_INTERFACES_AUTOMATION_H