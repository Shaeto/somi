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

#include <math.h>
#include <stddef.h>
#include <somi/scripting/lua.h>
#include "lua_utils.h"

#ifndef LUA_VERSION_NUM
#error please include lua.hpp first
#endif

std::string luaL_checkstdstring (lua_State *L, int arg)
{
    std::string r;
    size_t len;
    const char *s = lua_tolstring(L, arg, &len);
    if (!s)
    {
        luaL_typerror(L, arg, "LUA_TSTRING");
    }
    return r.assign(s, len);
}

#if LUA_VERSION_NUM > 501
int luaL_typerror (lua_State *L, int narg, const char *tname)
{
    const char *msg = lua_pushfstring(L, "%s expected, got %s",
                                      tname, luaL_typename(L, narg));
    return luaL_argerror(L, narg, msg);
}
#endif

std::string lua_numbertostring (double num)
{
    double frac, integ;

    frac = modf(num, &integ);

    if (frac == 0.0) {
	return std::to_string((long) integ);
    }

    return std::to_string(num);
}
