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

#include <somi/scripting/interpreter.h>
#include <somi/logfactory.h>
#include <stddef.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <vector>

#include "lua_mod_print_to_log.h"
#include "lauxlib.h"
#include "lua.h"

static int new_print(lua_State* L);

namespace somi
{

namespace lua
{

ModulePrintToLog::ModulePrintToLog()
{
    m_glob_methods = { { "print", new_print } };
}

std::vector<std::string> ModulePrintToLog::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Log" };
}

}
}

static int new_print(lua_State* L)
{
    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

    if (!inter)
        return luaL_error(L, "Can't get interpreter");

    std::string s;
    int nargs = lua_gettop(L);

    lua_getglobal(L, "tostring");
    for (int i = 1; i <= nargs; ++i)
    {
        lua_pushvalue(L, -1); /* function to be called */
        lua_pushvalue(L, i);  /* value to print */
        lua_call(L, 1, 1);
        size_t len = 0;
        const char* str = lua_tolstring(L, -1, &len); /* get result */
        if (!str)
            return luaL_error(L, "'tostring' must return a string to 'print'");
        if (i > 1)
            s.append("\t", 1);
        if (len)
            s.append(str, len);
        lua_pop(L, 1); /* pop result */
    }

    inter->scriptLogMessage(DELL_warning, s);

    return 0;
}
