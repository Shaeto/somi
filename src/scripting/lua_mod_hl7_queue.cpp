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

#include <somi/utils/fsutils.h>
#include <somi/utils/utils.h>
#include <somi/global_path.h>
#include <somi/hl7/message.h>
#include <somi/net/address.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <filesystem>
#include <fstream>
#include <new>
#include <utility>
#include <vector>

#include "lua_mod_hl7_queue.h"
#include "lua_mod_hl7.h"
#include "lauxlib.h"
#include "lua.h"

static int HL7Queue_route(lua_State* L);
static int HL7Queue_new(lua_State* L);
static int HL7Queue_gc(lua_State* L);

// HL7 network scripting
namespace somi
{

namespace lua
{

const char* ModuleHL7Queue::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".HL7.Queue";

ModuleHL7Queue::ModuleHL7Queue()
{
    m_meta_methods = { { "route", HL7Queue_route }, { "__gc", HL7Queue_gc } };

    m_class_methods = { { "new", HL7Queue_new } };
}

std::vector<std::string> ModuleHL7Queue::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".HL7.Queue" };
}

}
}

class SomiHL7QueueContainer
{
public:
    bool route(const somi::hl7::Message& msg, std::string storage, const std::string& host, int port)
    {
        if (storage.empty())
        {
            storage = "default";
        }

        std::string hl7_route_file_path = getStoragesPath() + storage + std::filesystem::path::preferred_separator + "hl7route";
        if (!somi::fsutil::pathExists(hl7_route_file_path))
        {
            if (!somi::fsutil::makeDirectory(hl7_route_file_path))
            {
                m_lastErrStr = "Failed to create folder " + hl7_route_file_path;
                return false;
            }
        }

        // this is a wrong sorting (zeros at end) added just for compatibility with old hl7 router
        std::string sort_part = u64to_ostr(getTimeMilliseconds());
        if (sort_part.length() < 16)
            sort_part += std::string(16 - sort_part.length(), '0');

        std::string hl7_route_file_name = sort_part + "_" + createGUID() + "_" + host + "_" + std::to_string(port);
        std::string hl7_route_file_full_path
            = hl7_route_file_path + std::filesystem::path::preferred_separator + hl7_route_file_name;

        std::string data = msg.toString();

        std::fstream wf(hl7_route_file_full_path, std::ios::out | std::ios::binary);
        if (!wf)
        {
            m_lastErrStr = "Failed to create file " + hl7_route_file_full_path;
            return false;
        }
        wf.write(data.data(), static_cast<std::streamsize>(data.length()));
        wf.close();

        std::ofstream out(hl7_route_file_full_path + ".out");
        out << "host=" << host << std::endl;
        out << "port=" << port << std::endl;

        return true;
    }

    const std::string& getLastErrorStr() const
    {
        return m_lastErrStr;
    }

private:
    std::string m_lastErrStr;
};

static inline SomiHL7QueueContainer* checkHL7Queue(lua_State* L, int index)
{
    SomiHL7QueueContainer** pi;
    luaL_checktype(L, index, LUA_TUSERDATA);
    pi = reinterpret_cast<SomiHL7QueueContainer**>(luaL_checkudata(L, index, somi::lua::ModuleHL7Queue::CLASS_TYPE));
    if (pi == nullptr || *pi == nullptr)
    {
        luaL_error(
            L, "bad argument (USERDATA(%s) expected, got %s)", somi::lua::ModuleHL7Queue::CLASS_TYPE, luaL_typename(L, index));
        return nullptr;
    }
    return *pi;
}

template<class... Args>
static SomiHL7QueueContainer* pushHL7Queue(lua_State* L, Args&&... args)
{
    void* p = lua_newuserdata(L, sizeof(SomiHL7QueueContainer));
    auto pi = new (p) SomiHL7QueueContainer{ std::forward<Args>(args)... };

    luaL_getmetatable(L, somi::lua::ModuleHL7Queue::CLASS_TYPE);
    lua_setmetatable(L, -2);

    return pi;
}

/**
 * @brief NS.HL7.Queue.route(msg, storage, host, port)
 *        NS.HL7.Queue.route(msg, storage, address)
 * @param msg     - hl7 message to send
 * @param storage - name of storage
 * @param host    - destination host
 * @param port    - destination port
 * @param address - destination address in schema 'hl7://host:port/'
 * @return true or false plus an error message as a second result
 *
 * This function put hl7 message into outgoing queue to send
 */
static int HL7Queue_route(lua_State* L)
{
    int argc = lua_gettop(L);

    SomiHL7QueueContainer* qc = checkHL7Queue(L, 1);
    const somi::lua::HL7Container* msg = somi::lua::ModuleHL7::get_object(L, 2);
    if (!msg || !msg->message())
        return luaL_argerror(L, 2, "Should be hl7 message");

    const char* storage = luaL_checkstring(L, 3);

    std::string host;
    int port = 0;

    if (argc == 5)
    {
        host = luaL_checkstring(L, 4);
        port = static_cast<int>(luaL_checkinteger(L, 5));
    }
    else if (argc == 4)
    {
        somi::net::Address adr(luaL_checkstring(L, 4));
        host = adr.host().tcp_address();
        port = adr.port().tcp_port();
    }
    else
    {
        return luaL_error(L, "Invalid argument count");
    }

    if (host.empty())
    {
        return luaL_error(L, "Invalid host. It can't be empty");
    }

    if (port < 0)
    {
        return luaL_error(L, "Invalid port");
    }

    bool res = qc->route(*(msg->message()), storage, host, port);

    lua_pushboolean(L, res);

    if (res)
        return 1;

    lua_pushstring(L, qc->getLastErrorStr().c_str());
    return 2;
}

/**
 * @brief NS.HL7.Queue.new
 * @return HL7 queue object
 *
 * This function create a new HL7 queue
 */
static int HL7Queue_new(lua_State* L)
{
    int argc = lua_gettop(L);

    switch (argc)
    {
        case 0:
            pushHL7Queue(L);
            break;
        default:
            luaL_error(L, "wrong number of arguments %d", argc);
    }

    return 1;
}

static int HL7Queue_gc(lua_State* L)
{
    SomiHL7QueueContainer* di = checkHL7Queue(L, 1);
    if (di)
        delete di;
    return 0;
}
