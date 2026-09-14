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
#include <somi/scripting/context.h>
#include <somi/utils/utils.h>
#include <somi/messenger.h>
#include <dcmtk/ofstd/oftypes.h>
#include <somi/scripting/module.h>
#include <unordered_map>
#include <vector>

#include "lua_mod_ipc.h"
#include "lua_utils.h"
#include "lua_mod_dicom.h"
#include "lauxlib.h"
#include "lua.h"

namespace somi {
namespace data {
class object;
}  // namespace data
}  // namespace somi

static int IPC_new_event(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleIPC::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".IPC";

ModuleIPC::ModuleIPC()
{
    m_class_methods = {
        { "newEvent", IPC_new_event },
    };
}

std::vector<std::string> ModuleIPC::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".IPC" };
}

}
}

/**
 * @brief NS.IPC.newEvent(name, data[, sender, recipient, uid, body])
 * @param name      - string, name of event
 * @param data      - table, list of events data
 * @param sender    - string, name of sender, by default "anonymous"
 * @param recipient - string, name of recipient, by default "*"
 * @param body      - string, body of event, by default ""
 * @param uid       - string, uid of event, by default will be create new UID
 * @return true or nil plus an error message as a second result
 *
 * This function send new event into IPC
 */
static int IPC_new_event(lua_State* L)
{
    auto state = somi::lua::Module::context(L);
    if (!state || !state->messenger)
        return luaL_error(L, "Can't get IPC messnger");

    int argc = lua_gettop(L);

    std::string name = luaL_checkstdstring(L, 1);

    Uint32 timeout = 0;

    std::string sender = (argc > 2) ? luaL_checkstdstring(L, 2) : "anonymous";
    std::string recipient = (argc > 3) ? luaL_checkstdstring(L, 3) : "*";
    std::string uid = (argc > 4) ? luaL_checkstdstring(L, 4) : createGUID();
    std::string body = (argc > 5) ? luaL_checkstdstring(L, 5) : "";

    std::string flags;
    std::string inreplyto;

    // TODO it should be change to list of values from libcontext
    std::unordered_map<std::string, std::string> data;
    std::string mo_name;
    const somi::data::object* mo = nullptr;

    // Parse DATA table, for userdata we should do a temp file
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
        if (lua_type(L, -2) != LUA_TUSERDATA)
        {
            const char* key = lua_tostring(L, -1);
            const char* value = lua_tostring(L, -2);
            data.emplace(key, value);
        }
        else
        {
            // we sholud store it into temp file
            const somi::lua::DicomContainer* v1 = somi::lua::ModuleDicom::get_object(L, 3);
            if (v1)
            {
                mo = v1->cobject();
                mo_name = "message.dcm";
            }
            else
            {
                return luaL_error(L, "Unsupported data type for event");
            }
        }
        // pop value + copy of key, leaving original key
        lua_pop(L, 2);
        // stack now contains: -1 => key; -2 => table
    }
    // stack now contains: -1 => table (when lua_next returns 0 it pops the key
    // but does not push anything.)
    // Pop table
    lua_pop(L, 1);
    // Stack is now the same as it was on entry to this function

    state->messenger->notifyCustomEvent(name, uid, inreplyto, body, sender, recipient, timeout, flags, data, mo_name, mo);

    lua_pushboolean(L, 1);
    return 1;
}
