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

#ifndef NSSOMI_LUA_UTILS_H
#define NSSOMI_LUA_UTILS_H

#include <string>
#include <string_view>
#include <optional>

#include "lua.h"

#ifndef LUA_VERSION_NUM
#error please include lua.hpp first
#endif

#if LUA_VERSION_NUM > 501
#define aux_getn(L, n) (luaL_checktype(L, n, LUA_TTABLE), luaL_len(L, n))
#else
#define aux_getn(L, n) (luaL_checktype(L, n, LUA_TTABLE), lua_objlen(L, n))
#endif

#if LUA_VERSION_NUM > 501
int luaL_typerror(lua_State* L, int narg, const char* tname);
#endif

std::string luaL_checkstdstring(lua_State* L, int arg);

std::string lua_numbertostring(double num);

inline const char* lua_pushstdstring(lua_State* L, const std::string& str)
{
    return lua_pushlstring(L, str.c_str(), str.length());
}

inline const char* lua_pushstdstring(lua_State* L, std::string_view str)
{
    return lua_pushlstring(L, str.data(), str.length());
}

std::optional<std::string> luaL_try_get_string(lua_State* L, int idx);

std::optional<lua_Integer> luaL_try_get_integer(lua_State* L, int idx);

#endif
