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

#include <somi/vendor.h>
#include <somi/data/udt.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/scripting/module.h>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

#include "lua_mod_udt.h"
#include "lua_utils.h"
#include "lauxlib.h"
#include "lua.h"

static int UDT_query(lua_State* L);
static int UDT_digest(lua_State* L);
static int UDT_append(lua_State* L);
static int UDT_remove(lua_State* L);
static int UDT_exists(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleUDT::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".UDT";

ModuleUDT::ModuleUDT()
{
    m_class_methods = {
        { "query", UDT_query },
        { "digest", UDT_digest },
        { "append", UDT_append },
        { "remove", UDT_remove },
        { "exists", UDT_exists },
    };
}

std::vector<std::string> ModuleUDT::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".UDT" };
}

}
}

// User Defined Tables

/**
 * @brief NS.UDT.query(table[, query])
 * @param table   - string, name of UDT table
 * @param query   - string, query for filter
 * @return table of data
 *
 * Load data from specified data and apply query filter.
 */
static int UDT_query(lua_State* L)
{
    int argc = lua_gettop(L);

    std::string document = luaL_checkstdstring(L, 1);
    if (document.empty())
        return luaL_argerror(L, 1, "Invalid document name");

    std::string query;
    if (argc > 1)
    {
        query = luaL_checkstdstring(L, 2);
    }

    try
    {
        if (!somi::data::getUDT())
            return luaL_error(L, "User Defined Tables is not initialized");

        const std::vector<std::vector<std::string>> r = somi::data::getUDT()->query(document, query);

        int recnum = 0;

        lua_newtable(L);

        for (auto const& i1 : r)
        {
            lua_pushnumber(L, ++recnum);
            lua_newtable(L);

            int fieldnum = 0;
            for (auto const& i2 : i1)
            {
                lua_pushnumber(L, ++fieldnum);
                lua_pushlstring(L, i2.c_str(), i2.length());
                lua_settable(L, -3);
            }
            lua_settable(L, -3);
        }
    }
    catch (std::runtime_error& e)
    {
        return luaL_error(L, e.what());
    }

    return 1;
}

/**
 * @brief NS.UDT.digest(table)
 * @param table   - string, name of UDT table
 * @return string with digest of table
 *
 * Calculate digest for specified table
 */
static int UDT_digest(lua_State* L)
{
    try
    {
        std::string document = luaL_checkstdstring(L, 1);

        if (document.empty())
            return luaL_argerror(L, 1, "Invalid document name");

        const std::string digest = somi::data::getUDT()->digest(document);

        lua_pushlstring(L, digest.c_str(), digest.length());
    }
    catch (std::runtime_error& e)
    {
        return luaL_error(L, e.what());
    }

    return 1;
}

/**
 * @brief NS.UDT.append(table, rows[, separator])
 * @param table     - string, name of UDT table
 * @param rows      - array, contains data {{columnName1 = data1}, {columnName2 = data2}} or [data1, data2]
 * @param separator - string, first char of string will be a separator
 * @return true or false plus an error message as a second result
 *
 * Create a new UDT table with specified name
 */
static int UDT_append(lua_State* L)
{
    try
    {
        int argc = lua_gettop(L);

        std::string document = luaL_checkstdstring(L, 1);
        if (document.empty())
            return luaL_argerror(L, 1, "Invalid document name");

        char separator = ',';
        if (argc > 2)
        {
            auto s = luaL_checkstring(L, 2);
            if (s)
                separator = *s;
        }

        std::vector<std::pair<std::string, std::string>> data;

        // create the new table
        // Push another reference to the table on top of the stack (so we know
        // where it is, and this function can work for negative, positive and
        // pseudo indices
        lua_pushvalue(L, 2);
        // stack now contains: -1 => table
        lua_pushnil(L);
        // stack now contains: -1 => nil; -2 => table
        while (lua_next(L, -2))
        {
            // stack now contains: -1 => value; -2 => key; -3 => table
            // copy the key so that lua_tostring does not modify the original
            lua_pushvalue(L, -2);
            // stack now contains: -1 => key; -2 => value; -3 => key; -4 => table
            const char* key = lua_tostring(L, -1);
            const char* value = lua_tostring(L, -2);
            data.emplace_back(key, value);
            // pop value + copy of key, leaving original key
            lua_pop(L, 2);
            // stack now contains: -1 => key; -2 => table
        }
        // stack now contains: -1 => table (when lua_next returns 0 it pops the key
        // but does not push anything.)
        // Pop table
        lua_pop(L, 1);
        // Stack is now the same as it was on entry to this function

        auto cond = somi::data::getUDT()->append(document, data, separator);
        if (cond.bad())
        {
            luaL_where(L, 1);
            lua_pushstring(L, cond.text());
            lua_concat(L, 2);
            return lua_error(L);
        }
    }
    catch (std::runtime_error& e)
    {
        return luaL_error(L, e.what());
    }

    return 0;
}

/**
 * @brief NS.UDT.remove(table)
 * @param table     - string, name of UDT table
 *
 * Remove the UDT table with specified name
 */
static int UDT_remove(lua_State* L)
{
    try
    {
        std::string document = luaL_checkstdstring(L, 1);
        if (document.empty())
            return luaL_argerror(L, 1, "Invalid document name");

        somi::data::getUDT()->remove(document);
    }
    catch (std::runtime_error& e)
    {
        return luaL_error(L, e.what());
    }

    return 0;
}

/**
 * @brief NS.UDT.exists(table)
 * @param table     - string, name of UDT table
 * @return true if tableis exists or false otherwise
 *
 * Check if the UDT table is exists
 */
static int UDT_exists(lua_State* L)
{
    bool res = false;
    try
    {
        std::string document = luaL_checkstdstring(L, 1);
        if (document.empty())
            return luaL_argerror(L, 1, "Invalid document name");

        res = somi::data::getUDT()->exists(document);
    }
    catch (std::runtime_error& e)
    {
        return luaL_error(L, e.what());
    }

    lua_pushboolean(L, res);
    return 1;
}
