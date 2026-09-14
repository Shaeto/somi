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
#include <somi/scripting/context.h>
#include <somi/logfactory.h>
#include <stddef.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <string_view>
#include <vector>

#include "lua_mod_log.h"
#include "lua_utils.h"
#include "lauxlib.h"
#include "lua.h"

#ifdef _MSC_VER
#include <windows.h>
#endif

static int LOG_debug(lua_State* L);
static int LOG_info(lua_State* L);
static int LOG_warn(lua_State* L);
static int LOG_error(lua_State* L);
static int LOG_prefix(lua_State* L);
static int LOG_storage(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleLog::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".Log";

ModuleLog::ModuleLog()
{
    m_class_methods = { { "debug", LOG_debug },
        { "info", LOG_info },
        { "warn", LOG_warn },
        { "error", LOG_error },
        { "prefix", LOG_prefix },
        { "storage", LOG_storage } };
}

std::vector<std::string> ModuleLog::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Log" };
}

}
}

// script logging
static int LOG_debug(lua_State* L)
{
    size_t len;
    const char* str = lua_tolstring(L, 1, &len);

    if (str)
    {
        somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);
        if (inter)
        {
            inter->scriptLogMessage(DELL_debug, std::string_view(str, len));
        }
    }

    return 0;
}

static int LOG_info(lua_State* L)
{
    size_t len;
    const char* str = lua_tolstring(L, 1, &len);

    if (str)
    {
        somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);
        if (inter)
        {
            inter->scriptLogMessage(DELL_informational, std::string_view(str, len));
        }
    }

    return 0;
}

static int LOG_warn(lua_State* L)
{
    size_t len;
    const char* str = lua_tolstring(L, 1, &len);

    if (str)
    {
        somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);
        if (inter)
        {
            inter->scriptLogMessage(DELL_warning, std::string_view(str, len));
        }
    }

    return 0;
}

static int LOG_error(lua_State* L)
{
    size_t len;
    const char* str = lua_tolstring(L, 1, &len);

    if (str)
    {
        somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

        if (inter)
        {
            inter->scriptLogMessage(DELL_error, std::string_view(str, len));
        }
    }

    return 0;
}

static int LOG_prefix(lua_State* L)
{
    int argc = lua_gettop(L);

    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

    if (inter && inter->logger())
    {
        if (argc > 0)
        {
            const char* str = luaL_checkstring(L, 1);

            if (str)
            {
                inter->logger()->addLogMetainfo("", str);
            }
        }
        else
        {
            std::string prefix = inter->logger()->getLogPrefix();

            lua_pushlstring(L, prefix.c_str(), prefix.length());

            return 1;
        }
    }

    return 0;
}

static int LOG_storage(lua_State* L)
{
    std::string name = luaL_checkstdstring(L, 1);

    auto state = somi::lua::Module::context(L);
    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

    if (inter && inter->logger() && state && state->logFactory)
    {
        SomiLogStorage* log = state->logFactory->getLogStorage("lua_" + name);

        if (log)
        {
            inter->logger()->setLogStorage(log);
        }
    }

    return 0;
}
