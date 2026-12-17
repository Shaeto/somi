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

#include <somi/scripting/registry.h>

#include <dcmtk/ofstd/ofcond.h>

namespace somi
{

namespace lua
{

OFCondition Registry::getScript([[maybe_unused]] const std::string& name, [[maybe_unused]] std::string& out)
{
    return EC_NotYetImplemented;
}

OFCondition Registry::loadScript([[maybe_unused]] Interpreter& inter, [[maybe_unused]] std::string name)
{
    return EC_NotYetImplemented;
}

}
}