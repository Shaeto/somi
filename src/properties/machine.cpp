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

#include <somi/properties/machine.h>
#include <somi/machine/library.h>
#include <somi/machine.h>

namespace somi
{

namespace props
{

// SOMI hardware id
std::string HardwareID::get() const
{
    std::string s;
    if (somi::machine::getMachine()) {
        somi::machine::getMachine()->getLocalHardwareId(s);
    }
    return s;
}

void HardwareID::set([[maybe_unused]] std::string value)
{
}

// SOMI serial number
std::string SerialNumber::get() const
{
    std::string s;
    if (somi::machine::getMachine()) {
        somi::machine::getMachine()->getLocalSerialNumber(s);
    }
    return s;
}

void SerialNumber::set([[maybe_unused]] std::string value)
{
}

}
}