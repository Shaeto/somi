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

#include <somi/scripting/context.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/data/container.h>
#include <utility>

namespace Json {
class Value;
}  // namespace Json

namespace somi
{

namespace lua
{

// machine state

OFCondition Context::store(Json::Value& state) const
{
    return cdata().store(state);
}

OFCondition Context::pushStringToStack(std::string&& str) const
{
    return data().insert(std::move(str), "stack", -1);
}

OFCondition Context::popStringFromStack(std::string& str) const
{
    return data().take(str, "stack", -1);
}

}
}