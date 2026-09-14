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
#include <somi/utils/fsutils.h>
#include <stddef.h>
#include <somi/hl7/message.h>
#include <somi/hl7/path.h>
#include <somi/scripting/module.h>
#include <fstream>
#include <exception>
#include <vector>

#include "lua_mod_hl7.h"
#include "lua_utils.h"
#include "lauxlib.h"

static int HL7_new(lua_State* L);
static int HL7_get(lua_State* L);
static int HL7_put(lua_State* L);
static int HL7_insert(lua_State* L);
static int HL7_remove(lua_State* L);
static int HL7_check_exists(lua_State* L);
static int HL7_sizeOf(lua_State* L);
static int HL7_nameOf(lua_State* L);
static int HL7_getFieldSeparator(lua_State* L);
static int HL7_setFieldSeparator(lua_State* L);
static int HL7_getComponentSeparator(lua_State* L);
static int HL7_setComponentSeparator(lua_State* L);
static int HL7_getSubComponentSeparator(lua_State* L);
static int HL7_setSubComponentSeparator(lua_State* L);
static int HL7_getRepetitionSeparator(lua_State* L);
static int HL7_setRepetitionSeparator(lua_State* L);
static int HL7_getEscapeCharacter(lua_State* L);
static int HL7_setEscapeCharacter(lua_State* L);
static int HL7_get_src_host(lua_State* L);
static int HL7_get_local_addr(lua_State* L);
static int HL7_get_local_port(lua_State* L);
static int HL7_gc(lua_State* L);
static int HL7_tostring(lua_State* L);
static int HL7_load(lua_State* L);
static int HL7_store(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleHL7::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".HL7Message";

ModuleHL7::ModuleHL7()
{
    m_meta_methods = { { "load", HL7_load },
        { "get", HL7_get },
        { "put", HL7_put },
        { "insert", HL7_insert },
        { "remove", HL7_remove },
        { "size", HL7_sizeOf },
        { "name", HL7_nameOf },
        { "exists", HL7_check_exists },
        { "getFieldSeparator", HL7_getFieldSeparator },
        { "setFieldSeparator", HL7_setFieldSeparator },
        { "getComponentSeparator", HL7_getComponentSeparator },
        { "setComponentSeparator", HL7_setComponentSeparator },
        { "getSubComponentSeparator", HL7_getSubComponentSeparator },
        { "setSubComponentSeparator", HL7_setSubComponentSeparator },
        { "getRepetitionSeparator", HL7_getRepetitionSeparator },
        { "setRepetitionSeparator", HL7_setRepetitionSeparator },
        { "getEscapeCharacter", HL7_getEscapeCharacter },
        { "setEscapeCharacter", HL7_setEscapeCharacter },
        { "srcHost", HL7_get_src_host },
        { "localAddr", HL7_get_local_addr },
        { "localPort", HL7_get_local_port },
        { "store", HL7_store },
        { "__gc", HL7_gc },
        { "__tostring", HL7_tostring } };

    m_class_methods = {
        { "new", HL7_new }
        /*{"load",          HL7_new_load}, add load constructor ? */
    };
}

std::vector<std::string> ModuleHL7::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".HL7Message", VENDOR_SPECIFIC_LUA_NAMESPACE ".HL7.Message" };
}

bool ModuleHL7::is_hl7_object(lua_State* state, int index)
{
    if (lua_type(state, index) != LUA_TUSERDATA)
        return false;

    HL7Container** pi = reinterpret_cast<HL7Container**>(luaL_testudata(state, index, somi::lua::ModuleHL7::CLASS_TYPE));

    return pi != nullptr && *pi != nullptr && (*pi)->cmessage() != nullptr;
}

HL7Container* ModuleHL7::get_object(lua_State* state, int index)
{
    if (lua_type(state, index) != LUA_TUSERDATA)
        return NULL;

    HL7Container** pi = reinterpret_cast<HL7Container**>(luaL_testudata(state, index, somi::lua::ModuleHL7::CLASS_TYPE));

    if (pi == nullptr || *pi == nullptr || (*pi)->cmessage() == nullptr)
        return nullptr;

    return *pi;
}

void ModuleHL7::put_object(lua_State* state, HL7Container* p)
{
    HL7Container** pi = reinterpret_cast<HL7Container**>(lua_newuserdata(state, sizeof(HL7Container*)));
    *pi = p;
    luaL_getmetatable(state, somi::lua::ModuleHL7::CLASS_TYPE);
    lua_setmetatable(state, -2);
}

}
}

static somi::lua::HL7Container* checkHL7(lua_State* L, int index)
{
    somi::lua::HL7Container** pmsg;
    luaL_checktype(L, index, LUA_TUSERDATA);
    pmsg = reinterpret_cast<somi::lua::HL7Container**>(luaL_checkudata(L, index, somi::lua::ModuleHL7::CLASS_TYPE));
    if (pmsg == nullptr || *pmsg == nullptr)
    {
        luaL_error(
            L, "bad argument (USERDATA(%s) expected, got %s)", somi::lua::ModuleHL7::CLASS_TYPE, luaL_typename(L, index));
        return nullptr;
    }
    return *pmsg;
}

static void pushHL7(lua_State* L, somi::lua::HL7Container* msg)
{
    somi::lua::HL7Container** pmsg
        = reinterpret_cast<somi::lua::HL7Container**>(lua_newuserdata(L, sizeof(somi::lua::HL7Container*)));
    *pmsg = msg;
    luaL_getmetatable(L, somi::lua::ModuleHL7::CLASS_TYPE);
    lua_setmetatable(L, -2);
}

static int HL7_new(lua_State* L)
{
    int argc = lua_gettop(L);

    switch (argc)
    {
        case 0:
        {
            auto msg = new somi::hl7::Message();
            pushHL7(L, new somi::lua::HL7Container(msg, true));
        }
        break;
        case 1:
        {
            const somi::lua::HL7Container* mo = checkHL7(L, 1);

            if (mo)
            {
                pushHL7(L, new somi::lua::HL7Container(new somi::hl7::Message(*mo->cmessage()), true));
            }
        }
        break;
        default:
            return luaL_error(L, "wrong number of arguments %d", argc);
    }

    return 1;
}

static int HL7_get(lua_State* L)
{
    int argc = lua_gettop(L);
    std::string res;

    const somi::lua::HL7Container* msg = checkHL7(L, 1);

    try
    {
        switch (argc)
        {
            case 1:
                res = msg->cmessage()->toString();
                break;
            case 2:
                if (lua_type(L, 2) == LUA_TSTRING)
                {
                    std::string path = luaL_checkstdstring(L, 2);
                    res = msg->cmessage()->toString(somi::hl7::Path(path));
                }
                else
                    res = msg->cmessage()->toString(somi::hl7::Path((size_t) luaL_checkinteger(L, 2)));
                break;
            case 3:
                res = msg->cmessage()->toString(somi::hl7::Path((size_t) luaL_checkinteger(L, 2), luaL_checkstring(L, 3)));
                break;
            case 4:
                res = msg->cmessage()->toString(somi::hl7::Path(
                    (size_t) luaL_checkinteger(L, 2), luaL_checkstring(L, 3), (size_t) luaL_checkinteger(L, 4)));
                break;
            case 5:
                res = msg->cmessage()->toString(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5)));
                break;
            case 6:
                res = msg->cmessage()->toString(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5),
                    (size_t) luaL_checkinteger(L, 6)));
                break;
            case 7:
                res = msg->cmessage()->toString(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5),
                    (size_t) luaL_checkinteger(L, 6),
                    (size_t) luaL_checkinteger(L, 7)));
                break;
            default:
                return luaL_error(L, "wrong number of arguments");
        }
    }
    catch (const std::exception& e)
    {
        return luaL_error(L, "failed to access HL7 message '%s'", e.what());
    }

    lua_pushlstring(L, res.c_str(), res.length());

    return 1;
}

static int HL7_put(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    std::string value = luaL_checkstdstring(L, 2);
    int argc = lua_gettop(L);
    bool bRes = false;

    if (!msg->message())
        return luaL_error(L, "read only HL7 object");

    try
    {
        switch (argc)
        {
            case 2:
                bRes = msg->message()->set(value);
                break;
            case 3:
                if (lua_type(L, 3) == LUA_TSTRING)
                {
                    bRes = msg->message()->set(somi::hl7::Path(luaL_checkstdstring(L, 3)), value);
                }
                else
                    bRes = msg->message()->set(somi::hl7::Path((size_t) luaL_checkinteger(L, 3)), value);
                break;
            case 4:
                bRes = msg->message()->set(somi::hl7::Path((size_t) luaL_checkinteger(L, 3), luaL_checkstring(L, 4)), value);
                break;
            case 5:
                bRes = msg->message()->set(
                    somi::hl7::Path((size_t) luaL_checkinteger(L, 3), luaL_checkstring(L, 4), (size_t) luaL_checkinteger(L, 5)),
                    value);
                break;
            case 6:
                bRes = msg->message()->set(somi::hl7::Path((size_t) luaL_checkinteger(L, 3),
                                               luaL_checkstring(L, 4),
                                               (size_t) luaL_checkinteger(L, 5),
                                               (size_t) luaL_checkinteger(L, 6)),
                    value);
                break;
            case 7:
                bRes = msg->message()->set(somi::hl7::Path((size_t) luaL_checkinteger(L, 3),
                                               luaL_checkstring(L, 4),
                                               (size_t) luaL_checkinteger(L, 5),
                                               (size_t) luaL_checkinteger(L, 6),
                                               (size_t) luaL_checkinteger(L, 7)),
                    value);
                break;
            case 8:
                bRes = msg->message()->set(somi::hl7::Path((size_t) luaL_checkinteger(L, 3),
                                               luaL_checkstring(L, 4),
                                               (size_t) luaL_checkinteger(L, 5),
                                               (size_t) luaL_checkinteger(L, 6),
                                               (size_t) luaL_checkinteger(L, 7),
                                               (size_t) luaL_checkinteger(L, 8)),
                    value);
                break;
            default:
                return luaL_error(L, "wrong number of arguments");
        }
    }
    catch (const std::exception& e)
    {
        return luaL_error(L, "failed to put data into HL7 message '%s'", e.what());
    }

    lua_pushboolean(L, bRes);

    return 1;
}

static int HL7_insert(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    std::string value = luaL_checkstdstring(L, 2);
    int argc = lua_gettop(L);
    bool bRes = false;

    if (!msg->message())
        return luaL_error(L, "read only HL7 object");

    try
    {
        switch (argc)
        {
            case 2:
                bRes = msg->message()->insert(value);
                break;
            case 3:
                if (lua_type(L, 3) == LUA_TSTRING)
                {
                    bRes = msg->message()->insert(somi::hl7::Path(luaL_checkstdstring(L, 3)), value);
                }
                else
                    bRes = msg->message()->insert(somi::hl7::Path((size_t) luaL_checkinteger(L, 3)), value);
                break;
            case 4:
                bRes = msg->message()->insert(somi::hl7::Path((size_t) luaL_checkinteger(L, 3), luaL_checkstring(L, 4)), value);
                break;
            case 5:
                bRes = msg->message()->insert(
                    somi::hl7::Path((size_t) luaL_checkinteger(L, 3), luaL_checkstring(L, 4), (size_t) luaL_checkinteger(L, 5)),
                    value);
                break;
            case 6:
                bRes = msg->message()->insert(somi::hl7::Path((size_t) luaL_checkinteger(L, 3),
                                                  luaL_checkstring(L, 4),
                                                  (size_t) luaL_checkinteger(L, 5),
                                                  (size_t) luaL_checkinteger(L, 6)),
                    value);
                break;
            case 7:
                bRes = msg->message()->insert(somi::hl7::Path((size_t) luaL_checkinteger(L, 3),
                                                  luaL_checkstring(L, 4),
                                                  (size_t) luaL_checkinteger(L, 5),
                                                  (size_t) luaL_checkinteger(L, 6),
                                                  (size_t) luaL_checkinteger(L, 7)),
                    value);
                break;
            case 8:
                bRes = msg->message()->insert(somi::hl7::Path((size_t) luaL_checkinteger(L, 3),
                                                  luaL_checkstring(L, 4),
                                                  (size_t) luaL_checkinteger(L, 5),
                                                  (size_t) luaL_checkinteger(L, 6),
                                                  (size_t) luaL_checkinteger(L, 7),
                                                  (size_t) luaL_checkinteger(L, 8)),
                    value);
                break;
            default:
                return luaL_error(L, "wrong number of arguments");
        }
    }
    catch (const std::exception& e)
    {
        return luaL_error(L, "failed to insert data into HL7 message '%s'", e.what());
    }

    lua_pushboolean(L, bRes);

    return 1;
}

static int HL7_remove(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    int argc = lua_gettop(L);

    if (!msg->message())
        return luaL_error(L, "read only HL7 object");

    try
    {
        switch (argc)
        {
            case 1:
                msg->message()->remove();
                break;
            case 2:
                if (lua_type(L, 2) == LUA_TSTRING)
                {
                    msg->message()->remove(somi::hl7::Path(luaL_checkstdstring(L, 2)));
                }
                else
                    msg->message()->remove(somi::hl7::Path((size_t) luaL_checkinteger(L, 2)));
                break;
            case 3:
                msg->message()->remove(somi::hl7::Path((size_t) luaL_checkinteger(L, 2), luaL_checkstring(L, 3)));
                break;
            case 4:
                msg->message()->remove(somi::hl7::Path(
                    (size_t) luaL_checkinteger(L, 2), luaL_checkstring(L, 3), (size_t) luaL_checkinteger(L, 4)));
                break;
            case 5:
                msg->message()->remove(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5)));
                break;
            case 6:
                msg->message()->remove(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5),
                    (size_t) luaL_checkinteger(L, 6)));
                break;
            case 7:
                msg->message()->remove(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5),
                    (size_t) luaL_checkinteger(L, 6),
                    (size_t) luaL_checkinteger(L, 7)));
                break;
            default:
                return luaL_error(L, "wrong number of arguments");
        }
    }
    catch (const std::exception& e)
    {
        return luaL_error(L, "failed to remove data from HL7 message '%s'", e.what());
    }

    return 0;
}

static int HL7_check_exists(lua_State* L)
{
    bool bExists = false;
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    int argc = lua_gettop(L);

    try
    {
        switch (argc)
        {
            case 2:
                if (lua_type(L, 2) == LUA_TSTRING)
                {
                    bExists = msg->cmessage()->exists(somi::hl7::Path(luaL_checkstdstring(L, 2)));
                }
                else
                    bExists = msg->cmessage()->exists(somi::hl7::Path((size_t) luaL_checkinteger(L, 2)));
                break;
            case 3:
                bExists = msg->cmessage()->exists(somi::hl7::Path((size_t) luaL_checkinteger(L, 2), luaL_checkstring(L, 3)));
                break;
            case 4:
                bExists = msg->cmessage()->exists(somi::hl7::Path(
                    (size_t) luaL_checkinteger(L, 2), luaL_checkstring(L, 3), (size_t) luaL_checkinteger(L, 4)));
                break;
            case 5:
                bExists = msg->cmessage()->exists(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5)));
                break;
            case 6:
                bExists = msg->cmessage()->exists(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5),
                    (size_t) luaL_checkinteger(L, 6)));
                break;
            case 7:
                bExists = msg->cmessage()->exists(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5),
                    (size_t) luaL_checkinteger(L, 6),
                    (size_t) luaL_checkinteger(L, 7)));
                break;
            default:
                return luaL_error(L, "wrong number of arguments");
        }
    }
    catch (const std::exception& e)
    {
        return luaL_error(L, "failed to check HL7 data existent '%s'", e.what());
    }

    lua_pushboolean(L, bExists);

    return 1;
}

static int HL7_sizeOf(lua_State* L)
{
    int size = 0;
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    int argc = lua_gettop(L);

    try
    {
        switch (argc)
        {
            case 1:
                size = msg->cmessage()->size();
                break;
            case 2:
                if (lua_type(L, 2) == LUA_TSTRING)
                {
                    size = msg->cmessage()->size(somi::hl7::Path(luaL_checkstdstring(L, 2)));
                }
                else
                    size = msg->cmessage()->size(somi::hl7::Path((size_t) luaL_checkinteger(L, 2)));
                break;
            case 3:
                size = msg->cmessage()->size(somi::hl7::Path((size_t) luaL_checkinteger(L, 2), luaL_checkstring(L, 3)));
                break;
            case 4:
                size = msg->cmessage()->size(somi::hl7::Path(
                    (size_t) luaL_checkinteger(L, 2), luaL_checkstring(L, 3), (size_t) luaL_checkinteger(L, 4)));
                break;
            case 5:
                size = msg->cmessage()->size(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5)));
                break;
            case 6:
                size = msg->cmessage()->size(somi::hl7::Path((size_t) luaL_checkinteger(L, 2),
                    luaL_checkstring(L, 3),
                    (size_t) luaL_checkinteger(L, 4),
                    (size_t) luaL_checkinteger(L, 5),
                    (size_t) luaL_checkinteger(L, 6)));
                break;
            default:
                return luaL_error(L, "wrong number of arguments");
        }
    }
    catch (const std::exception& e)
    {
        return luaL_error(L, "failed to check HL7 data size '%s'", e.what());
    }

    lua_pushinteger(L, size);

    return 1;
}

static int HL7_nameOf(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    lua_Integer segnum = luaL_checkinteger(L, 2);

    if (segnum == 0)
        return luaL_error(L, "invalid argument : segment number == 0");

    std::string name;
    try
    {
        name = msg->cmessage()->get((size_t) segnum - 1).name();
    }
    catch (const std::exception& e)
    {
        return luaL_error(L, "failed to get name of segment %d '%s'", (int) segnum, e.what());
    }

    lua_pushlstring(L, name.c_str(), name.length());

    return 1;
}

static int HL7_getFieldSeparator(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);

    lua_pushfstring(L, "%c", msg->cmessage()->config().getFieldSeparator());

    return 1;
}

static int HL7_setFieldSeparator(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    std::string value = luaL_checkstdstring(L, 2);

    if (!msg->message())
        return luaL_error(L, "read only HL7 object");

    msg->message()->config().setFieldSeparator(value.length() ? value[0] : 0);

    return 0;
}

static int HL7_getComponentSeparator(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);

    lua_pushfstring(L, "%c", msg->cmessage()->config().getComponentSeparator());

    return 1;
}

static int HL7_setComponentSeparator(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    std::string value = luaL_checkstdstring(L, 2);

    if (!msg->message())
        return luaL_error(L, "read only HL7 object");

    msg->message()->config().setComponentSeparator(value.length() ? value[0] : 0);

    return 0;
}

static int HL7_getSubComponentSeparator(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);

    lua_pushfstring(L, "%c", msg->cmessage()->config().getSubComponentSeparator());

    return 1;
}

static int HL7_setSubComponentSeparator(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    std::string value = luaL_checkstdstring(L, 2);

    if (!msg->message())
        return luaL_error(L, "read only HL7 object");

    msg->message()->config().setSubComponentSeparator(value.length() ? value[0] : 0);

    return 0;
}

static int HL7_getRepetitionSeparator(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);

    lua_pushfstring(L, "%c", msg->cmessage()->config().getRepetitionSeparator());

    return 1;
}

static int HL7_setRepetitionSeparator(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    std::string value = luaL_checkstdstring(L, 2);

    if (!msg->message())
        return luaL_error(L, "read only HL7 object");

    msg->message()->config().setRepetitionSeparator(value.length() ? value[0] : 0);

    return 0;
}

static int HL7_getEscapeCharacter(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);

    lua_pushfstring(L, "%c", msg->cmessage()->config().getEscapeCharacter());

    return 1;
}

static int HL7_setEscapeCharacter(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    std::string value = luaL_checkstdstring(L, 2);

    if (!msg->message())
        return luaL_error(L, "read only HL7 object");

    msg->message()->config().setEscapeCharacter(value.length() ? value[0] : 0);

    return 0;
}

static int HL7_get_src_host(lua_State* L)
{
    std::string value;
    const somi::lua::HL7Container* msg = checkHL7(L, 1);

    if (msg)
    {
        value = msg->getSourceHost();
    }

    lua_pushlstring(L, value.c_str(), value.length());

    return 1;
}

static int HL7_get_local_addr(lua_State* L)
{
    std::string value;
    const somi::lua::HL7Container* msg = checkHL7(L, 1);

    if (msg)
    {
        value = msg->getLocalAddr();
    }

    lua_pushlstring(L, value.c_str(), value.length());

    return 1;
}

static int HL7_get_local_port(lua_State* L)
{
    int value = -1;
    const somi::lua::HL7Container* msg = checkHL7(L, 1);

    if (msg)
    {
        value = msg->getLocalPort();
    }

    lua_pushinteger(L, value);

    return 1;
}

static int HL7_gc(lua_State* L)
{
    int index = 1;

    if (lua_type(L, index) == LUA_TUSERDATA)
    {
        somi::lua::HL7Container** pi
            = reinterpret_cast<somi::lua::HL7Container**>(luaL_checkudata(L, index, somi::lua::ModuleHL7::CLASS_TYPE));
        if (pi)
        {
            if (*pi)
                delete *pi;
        }
    }

    return 0;
}

static int HL7_tostring(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);

    if (msg)
    {
        std::string str = msg->cmessage()->toString();
        lua_pushlstring(L, str.c_str(), str.length());

        return 1;
    }

    return 0;
}

static int HL7_load(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    std::string path = luaL_checkstdstring(L, 2);

    if (!msg->message())
        return luaL_error(L, "read only HL7 object");

    if (path.length() && somi::fsutil::pathExists(path, 1))
    {
        try
        {
            std::ifstream file(path, std::ios::binary);
            if (!file.is_open())
                return luaL_error(L, "Failed to open HL7 Message file '%s'", path.c_str());

            if (!msg->message()->fromStream(file))
                return luaL_error(L, "Failed to read HL7 Message from file '%s'", path.c_str());
        }
        catch (const std::exception& e)
        {
            return luaL_error(L, "Failed to read HL7 Message from file '%s': %s", path.c_str(), e.what());
        }
    }
    else
    {
        return luaL_error(L, "Invalid input file name");
    }

    return 0;
}

static int HL7_store(lua_State* L)
{
    const somi::lua::HL7Container* msg = checkHL7(L, 1);
    std::string path = luaL_checkstdstring(L, 2);

    if (path.empty())
        return luaL_error(L, "Invalid output file name");

    try
    {
        std::ofstream file(path, std::ios::binary);
        if (!file.is_open())
            return luaL_error(L, "Failed to open file '%s'", path.c_str());

        if (!msg->cmessage()->toStream(file, false))
            return luaL_error(L, "Failed to write HL7 Message to file '%s'", path.c_str());
    }
    catch (const std::exception& e)
    {
    }

    return 0;
}
