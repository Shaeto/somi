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
