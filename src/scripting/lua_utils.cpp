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

#include <math.h>
#include <stddef.h>
#include <somi/scripting/lua.h>
#include "lua_utils.h"

#ifndef LUA_VERSION_NUM
#error please include lua.hpp first
#endif

std::string luaL_checkstdstring(lua_State* L, int arg)
{
    size_t len;
    const char* s = lua_tolstring(L, arg, &len);
    if (!s)
    {
        luaL_typerror(L, arg, "LUA_TSTRING");
    }
    return std::string{ s, len };
}

#if LUA_VERSION_NUM > 501
int luaL_typerror(lua_State* L, int narg, const char* tname)
{
    const char* msg = lua_pushfstring(L, "%s expected, got %s", tname, luaL_typename(L, narg));
    return luaL_argerror(L, narg, msg);
}
#endif

std::string lua_numbertostring(double num)
{
    double frac, integ;

    frac = modf(num, &integ);

    if (frac == 0.0)
    {
        return std::to_string(integ);
    }

    return std::to_string(num);
}

std::optional<std::string> luaL_try_get_string(lua_State* L, int idx)
{
    size_t len;
    const char* s = lua_tolstring(L, idx, &len);
    if (!s)
    {
        return std::nullopt;
    }
    return std::string{ s, len };
}

std::optional<lua_Integer> luaL_try_get_integer(lua_State* L, int idx)
{
    int isnum = 0;
    lua_Integer res = lua_tointegerx(L, idx, &isnum);
    if (isnum)
    {
        return res;
    }
    return std::nullopt;
}
