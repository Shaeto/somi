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

#ifndef NSSOMI_LUA_UTILS_H
#define NSSOMI_LUA_UTILS_H

#include <string>
#include <string_view>

#include "lua.h"

#ifndef LUA_VERSION_NUM
#error please include lua.hpp first
#endif

#if LUA_VERSION_NUM > 501
#define aux_getn(L,n)  \
    (luaL_checktype(L, n, LUA_TTABLE), luaL_len(L, n))
#else
#define aux_getn(L,n)  \
    (luaL_checktype(L, n, LUA_TTABLE), lua_objlen(L, n))
#endif

#if LUA_VERSION_NUM > 501
int luaL_typerror (lua_State *L, int narg, const char *tname);
#endif

std::string luaL_checkstdstring (lua_State *L, int arg);

std::string lua_numbertostring (double num);

inline const char* lua_pushstdstring(lua_State* L, const std::string& str)
{
    return lua_pushlstring(L, str.c_str(), str.length());
}

inline const char* lua_pushstdstring(lua_State* L, std::string_view str)
{
    return lua_pushlstring(L, str.data(), str.length());
}


#endif
