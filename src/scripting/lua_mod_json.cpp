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
#include <json/value.h>
#include <json/reader.h>
#include <json/writer.h>
#include <math.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <somi/scripting/module.h>
#include <exception>
#include <memory>
#include <stdexcept>
#include <vector>

#include "lua_mod_json.h"
#include "lua_utils.h"
#include "json/config.h"
#include "json/forwards.h"
#include "lauxlib.h"

static int Json_new_object(lua_State* L);
static int Json_new_array(lua_State* L);
static int Json_decode_to_lua(lua_State* L);
static int Json_encode_from_lua(lua_State* L);
static int Json_gc(lua_State* L);

static const char* const* json_array;
static const char* const* json_object;

#if LONG_MAX > ((1UL << 31) - 1)
#define json_lightudata_mask(ludata) (reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(ludata) & ((1UL << 47) - 1))))

#else
#define json_lightudata_mask(ludata) (ludata)
#endif

namespace somi
{

namespace lua
{

const char* ModuleJson::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".Json";

ModuleJson::ModuleJson()
{
    m_meta_methods = { { "__gc", Json_gc } };

    m_class_methods = { { "null", reinterpret_cast<void*>(NULL) },
        { "array", Json_new_array },
        { "object", Json_new_object },
        { "decode", Json_decode_to_lua },
        { "encode", Json_encode_from_lua } };
}

std::vector<std::string> ModuleJson::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Json" };
}

void ModuleJson::onRegister(lua_State* l) const
{
    lua_pushlightuserdata(l, json_lightudata_mask(&json_array));
    lua_newtable(l);
    lua_rawset(l, LUA_REGISTRYINDEX);

    lua_pushlightuserdata(l, json_lightudata_mask(&json_object));
    lua_newtable(l);
    lua_rawset(l, LUA_REGISTRYINDEX);
}

}
}

static int Json_new_object(lua_State* L)
{
    lua_createtable(L, 0, 0);

    // mark table as object
    lua_pushlightuserdata(L, json_lightudata_mask(&json_object));
    lua_rawget(L, LUA_REGISTRYINDEX);
    lua_setmetatable(L, -2);

    return 1;
}

static int Json_new_array(lua_State* L)
{
    lua_createtable(L, 0, 0);

    // mark table as array (flag for conversion back to json)
    lua_pushlightuserdata(L, json_lightudata_mask(&json_array));
    lua_rawget(L, LUA_REGISTRYINDEX);
    lua_setmetatable(L, -2);

    return 1;
}

static int json_value_to_lua(lua_State* L, const Json::Value& value)
{
    switch (value.type())
    {
        case Json::nullValue:
        {
            lua_pushlightuserdata(L, NULL);
        }
        break;
        case Json::intValue:
        {
            lua_pushinteger(L, value.asInt());
        }
        break;
        case Json::uintValue:
        {
            lua_pushinteger(L, value.asUInt());
        }
        break;
        case Json::realValue:
        {
            lua_pushnumber(L, value.asDouble());
        }
        break;
        case Json::stringValue:
        {
            std::string s = value.asString();
            lua_pushlstring(L, s.c_str(), s.length());
        }
        break;
        case Json::booleanValue:
        {
            lua_pushboolean(L, value.asBool() ? 1 : 0);
        }
        break;
        case Json::arrayValue:
        {
            lua_createtable(L, static_cast<int>(value.size()), 0);

            // mark table as array (flag for conversion back to json)
            lua_pushlightuserdata(L, json_lightudata_mask(&json_array));
            lua_rawget(L, LUA_REGISTRYINDEX);
            lua_setmetatable(L, -2);

            Json::ArrayIndex size = value.size();
            for (Json::ArrayIndex i = 1; i <= size; ++i)
            {
                lua_pushnumber(L, i);
                json_value_to_lua(L, value[i - 1]);
                lua_rawset(L, -3);
            }
        }
        break;
        case Json::objectValue:
        {
            lua_createtable(L, 0, static_cast<int>(value.size()));

            // mark table as object
            lua_pushlightuserdata(L, json_lightudata_mask(&json_object));
            lua_rawget(L, LUA_REGISTRYINDEX);
            lua_setmetatable(L, -2);

            Json::Value::Members members(value.getMemberNames());
            for (Json::Value::Members::iterator it = members.begin(); it != members.end(); ++it)
            {
                const JSONCPP_STRING& name = *it;
                lua_pushlstring(L, name.data(), name.length());
                json_value_to_lua(L, value[name]);
                lua_rawset(L, -3);
            }
        }
        break;
        default:
            return 0;
    }
    return 1;
}

static int Json_decode_to_lua(lua_State* L)
{
    size_t lenJson;
    const char* strJson = luaL_checklstring(L, 1, &lenJson);

    Json::CharReaderBuilder rbuilder;
    rbuilder["collectComments"] = false;

    std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());

    try
    {
        std::string errorbuffer;
        Json::Value json;

        if (!reader->parse(strJson, strJson + lenJson, &json, &errorbuffer))
            throw std::invalid_argument(errorbuffer);

        if (!json_value_to_lua(L, json))
        {
            throw std::invalid_argument("failed to convert json to lua");
        }
    }
    catch (const std::exception& e)
    {
        lua_pushboolean(L, false);
        lua_pushfstring(L, "failed to decode json: %s", e.what());
        return 2;
    }

    return 1;
}

Json::Value lua_value_to_json(lua_State* L, int index)
{
    if (index < 0)
    {
        // switch to absolute addressing
        index = lua_gettop(L) + 1 + index;
    }

    int value_type = lua_type(L, index);

    if (value_type == LUA_TLIGHTUSERDATA)
    {
        if (lua_touserdata(L, index) == NULL)
        {
            value_type = LUA_TNIL;
        }
        else if (lua_touserdata(L, index) == json_lightudata_mask(&json_array))
        {
            value_type = LUA_TTABLE;
        }
    }

    switch (value_type)
    {
        case LUA_TTABLE:
        {
            int has_metatable = lua_getmetatable(L, index);

            int as_array = 0;

            if (has_metatable)
            {
                lua_pushlightuserdata(L, json_lightudata_mask(&json_array));
                lua_rawget(L, LUA_REGISTRYINDEX);
                as_array = lua_rawequal(L, -1, -2);
                lua_pop(L, 2);
            }

            if (!as_array)
            {
                // if table contains only table we prefere to create it as an array
                as_array = 1;

                // start key
                lua_pushnil(L);
                while (lua_next(L, index) != 0)
                {
                    /* table, key, value */
                    int valtype = lua_type(L, -1);
                    //                int keytype = lua_type(L, -2);

                    if (valtype != LUA_TTABLE)
                    {
                        as_array = 0;
                        lua_pop(L, 1);
                        break;
                    }
                    /* removes 'value'; keeps 'key' for next iteration */
                    lua_pop(L, 1);
                }
            }

            if (as_array)
            {
                Json::Value json(Json::arrayValue);

                int n = static_cast<int>(luaL_len(L, index));
                for (int i = 1; i <= n; i++)
                {
                    lua_rawgeti(L, index, i);
                    json[static_cast<Json::ArrayIndex>(i) - 1] = lua_value_to_json(L, -1);
                    lua_pop(L, 1);
                }
                return json;
            }
            else
            {
                Json::Value json(Json::objectValue);

                // start key
                lua_pushnil(L);
                while (lua_next(L, index) != 0)
                {
                    /* table, key, value */
                    int keytype = lua_type(L, -2);

                    if (keytype == LUA_TNUMBER)
                    {
                        double num = lua_tonumber(L, -2);

                        json[lua_numbertostring(num)] = lua_value_to_json(L, -1);
                    }
                    else if (keytype == LUA_TSTRING)
                    {
                        size_t s_name_len = 0;
                        const char* s_name = lua_tolstring(L, -2, &s_name_len);
                        json[JSONCPP_STRING(s_name, s_name_len)] = lua_value_to_json(L, -1);
                    }
                    else
                    {
                        luaL_error(L, "unsupported table key type");
                    }
                    /* removes 'value'; keeps 'key' for next iteration */
                    lua_pop(L, 1);
                }
                return json;
            }
        }
        break;
        case LUA_TSTRING:
        {
            size_t s_name_len = 0;
            const char* s_name = lua_tolstring(L, index, &s_name_len);

            return Json::Value(JSONCPP_STRING(s_name, s_name_len));
        }
        case LUA_TNUMBER:
        {
            double frac, integ;

            double num = lua_tonumber(L, index);
            frac = modf(num, &integ);

            if (frac == 0.0)
            {
                return Json::Value(static_cast<long>(integ));
            }
            else
            {
                double n = lua_tonumber(L, index);

                return Json::Value(n);
            }
        }
        break;
        case LUA_TBOOLEAN:
        {
            return Json::Value(lua_toboolean(L, index) == 0 ? false : true);
        }
        case LUA_TNIL:
            return Json::Value(Json::nullValue);
        default:
            luaL_error(L, "unsupported type");
    }

    // just to suppress warning
    return Json::Value(Json::nullValue);
}

static int Json_encode_from_lua(lua_State* L)
{
    try
    {
        Json::Value json = lua_value_to_json(L, -1);

        Json::StreamWriterBuilder builder;
        std::string output = Json::writeString(builder, json);
        lua_pushlstring(L, output.data(), output.length());
    }
    catch (std::exception& e)
    {
        lua_pushnil(L);
        lua_pushfstring(L, "failed to encode json: %s", e.what());
    }
    return 1;
}

// cppcheck-suppress constParameterCallback
static int Json_gc([[maybe_unused]] lua_State* L)
{
    return 0;
}

bool somi::lua::ModuleJson::is_json_object(lua_State* state, int index)
{
    int value_type = lua_type(state, index);

    if (value_type == LUA_TLIGHTUSERDATA)
    {
        const void* ud = lua_touserdata(state, index);

        if (ud == json_lightudata_mask(&json_array) || ud == json_lightudata_mask(&json_object))
        {
            return true;
        }
    }

    return false;
}

Json::Value somi::lua::ModuleJson::get_object(lua_State* state, int index)
{
    return lua_value_to_json(state, index);
}

void somi::lua::ModuleJson::put_object(lua_State* state, const Json::Value& json)
{
    json_value_to_lua(state, json);
}
