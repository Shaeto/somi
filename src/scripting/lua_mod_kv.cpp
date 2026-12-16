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
#include <somi/data/keyvalues.h>
#include <somi/scripting/context.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <somi/scripting/module.h>
#include <vector>

#include "lua_mod_kv.h"
#include "lua_utils.h"
#include "lauxlib.h"
#include "lua.h"

static int KeyValue_get(lua_State* L);
static int KeyValue_put(lua_State* L);
static int KeyValue_gc(lua_State* L);
static int KeyValue_new(lua_State* L);
static int keyvalue(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleKeyValue::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".KeyValue";

ModuleKeyValue::ModuleKeyValue()
{
    m_meta_methods = {
        { "__gc", KeyValue_gc },
        { "__index", KeyValue_get },
        { "__newindex", KeyValue_put },
        { "get", KeyValue_get },
        { "put", KeyValue_put }
        //    {"remove",        KeyValue_remove},
    };

    m_class_methods = { { "new", KeyValue_new } };

    m_glob_methods = { { "keyvalue", keyvalue } };
}

class ScriptMemoryAccess
{
public:
    ScriptMemoryAccess(somi::data::KeyValues* memcache, const std::string& keyname, unsigned int lifetime)
    : m_memcache(memcache)
    , m_keyname(keyname)
    , m_lifetime(lifetime)
    {
    }

    bool getValue(std::string& value)
    {
        if (!m_memcache)
            return false;

        return m_memcache->getValue(m_keyname, value, m_lifetime).good();
    }

    void setValue(const std::string& value)
    {
        if (m_memcache)
            m_memcache->setValue(m_keyname, m_lifetime, value);
    }

protected:
private:
    somi::data::KeyValues* m_memcache;

    // имя ключа в базе KV
    std::string m_keyname;

    // время жизни ключа в базе KV
    unsigned int m_lifetime;
};

std::vector<std::string> ModuleKeyValue::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".KeyValue" };
}

}
}

static int KeyValue_get(lua_State* L)
{
    somi::lua::ScriptMemoryAccess** ma
        = reinterpret_cast<somi::lua::ScriptMemoryAccess**>(luaL_checkudata(L, -1, somi::lua::ModuleKeyValue::CLASS_TYPE));

    if (ma == nullptr || *ma == nullptr)
    {
        luaL_error(
            L, "bad argument (USERDATA(%s) expected, got %s)", somi::lua::ModuleKeyValue::CLASS_TYPE, luaL_typename(L, -1));
        return 0;
    }

    std::string value;
    bool result = (*ma)->getValue(value);

    if (result)
    {
        lua_pushlstring(L, value.c_str(), value.length());
        return 1;
    }

    return 0;
}

static int KeyValue_put(lua_State* L)
{
    somi::lua::ScriptMemoryAccess** ma
        = reinterpret_cast<somi::lua::ScriptMemoryAccess**>(luaL_checkudata(L, -2, somi::lua::ModuleKeyValue::CLASS_TYPE));

    if (ma == nullptr || *ma == nullptr)
    {
        luaL_error(
            L, "bad argument (USERDATA(%s) expected, got %s)", somi::lua::ModuleKeyValue::CLASS_TYPE, luaL_typename(L, -2));
        return 0;
    }

    std::string val = luaL_checkstdstring(L, -1);

    (*ma)->setValue(val);

    return 0;
}

static int KeyValue_gc(lua_State* L)
{
    somi::lua::ScriptMemoryAccess** ma
        = reinterpret_cast<somi::lua::ScriptMemoryAccess**>(luaL_checkudata(L, 1, somi::lua::ModuleKeyValue::CLASS_TYPE));

    if (ma)
    {
        if (*ma)
            delete *ma;
        *ma = NULL;
    }

    return 0;
}

static int KeyValue_new(lua_State* L)
{
    std::string memKey = luaL_checkstdstring(L, 1);
    lua_Integer lifetime = luaL_checkinteger(L, 2);

    if (lifetime < 0)
        lifetime = 60;

    auto state = somi::lua::Module::context(L);
    if (!state)
    {
        return luaL_error(L, "execution context is not available");
    }

    if (!state->cacheKeyValue)
    {
        return luaL_error(L, "key/value manager is not available");
    }

    somi::lua::ScriptMemoryAccess** ma
        = reinterpret_cast<somi::lua::ScriptMemoryAccess**>(lua_newuserdata(L, sizeof(somi::lua::ScriptMemoryAccess*)));
    *ma = new somi::lua::ScriptMemoryAccess(state->cacheKeyValue, memKey, static_cast<unsigned int>(lifetime));

    luaL_getmetatable(L, somi::lua::ModuleKeyValue::CLASS_TYPE);
    lua_setmetatable(L, -2);

    return 1;
}

static int keyvalue(lua_State* L)
{
    std::string memKey = luaL_checkstdstring(L, 1);
    lua_Integer lifetime = luaL_checkinteger(L, 2);

    if (lifetime < 0)
        lifetime = 60;

    auto state = somi::lua::Module::context(L);
    if (!state)
    {
        return luaL_error(L, "execution context is not available");
    }

    if (!state->cacheKeyValue)
    {
        return luaL_error(L, "key/value manager is not available");
    }

    somi::lua::ScriptMemoryAccess** ma
        = reinterpret_cast<somi::lua::ScriptMemoryAccess**>(lua_newuserdata(L, sizeof(somi::lua::ScriptMemoryAccess*)));

    *ma = new somi::lua::ScriptMemoryAccess(state->cacheKeyValue, memKey, static_cast<unsigned int>(lifetime));

    luaL_newmetatable(L, somi::lua::ModuleKeyValue::CLASS_TYPE);

    lua_pushcfunction(L, KeyValue_get);
    lua_setfield(L, -2, "__index");

    lua_pushcfunction(L, KeyValue_put);
    lua_setfield(L, -2, "__newindex");

    lua_pushcfunction(L, KeyValue_gc);
    lua_setfield(L, -2, "__gc");

    lua_setmetatable(L, -2);

    return 1;
}
