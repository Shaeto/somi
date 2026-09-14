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
#include <somi/interface/machine.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <vector>

#include "lua_mod_machine.h"
#include "lauxlib.h"
#include "lua.h"

static int _machine_id(lua_State* L);
static int _machine_serial(lua_State* L);

namespace somi
{

namespace lua
{

ModuleMachine::ModuleMachine()
{
    m_class_methods = { { "serial", _machine_serial }, { "id", _machine_id } };
}

std::vector<std::string> ModuleMachine::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Machine" };
}

}
}

static int _machine_serial(lua_State* L)
{
    auto state = somi::lua::Module::context(L);
    if (!state)
    {
        return luaL_error(L, "execution context is not available");
    }

    std::string serial;
    if (state->machine)
    {
        state->machine->getLocalSerialNumber(serial);
    }
    else
        serial = "test0000";

    lua_pushlstring(L, serial.c_str(), serial.length());

    return 1;
}

static int _machine_id(lua_State* L)
{
    auto state = somi::lua::Module::context(L);
    if (!state)
    {
        return luaL_error(L, "execution context is not available");
    }

    std::string s;
    if (state->machine)
    {
        state->machine->getLocalHardwareId(s);
    }
    else
        s = "hwid00000000";

    lua_pushlstring(L, s.c_str(), s.length());

    return 1;
}
