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
#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <somi/data/container.h>
#include <somi/dataobj.h>
#include <somi/hl7/message.h>
#include <somi/scripting/module.h>
#include <functional>
#include <memory>
#include <utility>
#include <variant>
#include <vector>

#include "lua_mod_context.h"
#include "lua_utils.h"
#include "lua_mod_dicom.h"
#include "lua_mod_hl7.h"
#include "lua_mod_json.h"
#include "json/value.h"
#include "lauxlib.h"
#include "lua.h"

static int Context_get(lua_State* L);
static int Context_put(lua_State* L);
static int Context_take(lua_State* L);
static int Context_remove(lua_State* L);
static int Context_insert(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleContext::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".Context";

ModuleContext::ModuleContext()
{
    m_class_methods = { { "get", Context_get },
        { "take", Context_take },
        { "remove", Context_remove },
        { "insert", Context_insert },
        { "put", Context_put } };
}

std::vector<std::string> ModuleContext::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Context" };
}

}
}

/**
 * @brief NS.Context.take(name[, pos])
 * @param name      - string, documents folder name
 * @param pos       - integer, optional, document position in folder, default is 0
 * @return nil or document
 *
 * This function takes document from context folder. In case of error it returns nil
 */
static int Context_take(lua_State* L)
{
    int argc = lua_gettop(L);

    const somi::lua::Context* state = somi::lua::Module::context(L);
    if (!state)
    {
        return 0;
    }

    lua_Integer pos = 0;
    std::string folder = luaL_checkstdstring(L, 1);

    if (argc >= 2)
    {
        pos = luaL_checkinteger(L, 2);
    }

    struct DocumentToLuaVisitor
    {
        DocumentToLuaVisitor(lua_State* L) : m_lua_state(L), num_results(0)
        {
        }

        void operator()(int i)
        {
            lua_pushinteger(m_lua_state, i);
            num_results++;
        }

        void operator()(const std::string& s)
        {
            lua_pushlstring(m_lua_state, s.c_str(), s.length());
            num_results++;
        }

        void operator()(const Json::Value& json)
        {
            somi::lua::ModuleJson::put_object(m_lua_state, json);
            num_results++;
        }

        void operator()(std::unique_ptr<somi::hl7::Message>& message)
        {
            if (message)
            {
                somi::lua::ModuleHL7::put_object(m_lua_state, new somi::lua::HL7Container(message.release(), true));
                num_results++;
            }
        }

        void operator()(std::unique_ptr<somi::data::object>& dataset)
        {
            if (dataset)
            {
                somi::lua::ModuleDicom::put_object(m_lua_state, new somi::lua::DicomContainer(dataset.release(), true));
                num_results++;
            }
        }

        void operator()(const somi::hl7::Message* message)
        {
            if (message)
            {
                somi::lua::ModuleHL7::put_object(m_lua_state, new somi::lua::HL7Container(message, false));
                num_results++;
            }
        }

        void operator()(const somi::data::object* dataset)
        {
            if (dataset)
            {
                somi::lua::ModuleDicom::put_object(m_lua_state, new somi::lua::DicomContainer(dataset, false));
                num_results++;
            }
        }

        lua_State* m_lua_state;
        unsigned int num_results;
    };

    somi::data::AutomationContainer::DataType document;

    OFCondition cond = state->data().take(document, folder, pos);
    if (cond.bad())
        return 0;

    DocumentToLuaVisitor visitor(L);

    std::visit(visitor, document);

    return static_cast<int>(visitor.num_results);
}

static int Context_get(lua_State* L)
{
    int argc = lua_gettop(L);

    const somi::lua::Context* state = somi::lua::Module::context(L);
    if (!state)
    {
        return 0;
    }

    lua_Integer pos = 0;
    std::string folder = luaL_checkstdstring(L, 1);

    if (argc >= 2)
    {
        pos = luaL_checkinteger(L, 2);
    }

    struct DocumentToLuaVisitor
    {
        DocumentToLuaVisitor(lua_State* L) : m_lua_state(L), num_results(0)
        {
        }

        void operator()(int i)
        {
            lua_pushinteger(m_lua_state, i);
            num_results++;
        }

        void operator()(const std::string& s)
        {
            lua_pushlstring(m_lua_state, s.c_str(), s.length());
            num_results++;
        }

        void operator()(const Json::Value& json)
        {
            somi::lua::ModuleJson::put_object(m_lua_state, json);
            num_results++;
        }

        void operator()(const std::unique_ptr<somi::hl7::Message>& message)
        {
            if (message)
            {
                somi::lua::ModuleHL7::put_object(m_lua_state, new somi::lua::HL7Container(message.get(), false));
                num_results++;
            }
        }

        void operator()(const std::unique_ptr<somi::data::object>& dataset)
        {
            if (dataset)
            {
                somi::lua::ModuleDicom::put_object(m_lua_state, new somi::lua::DicomContainer(dataset.get(), false));
                num_results++;
            }
        }

        void operator()(const somi::hl7::Message* message)
        {
            if (message)
            {
                somi::lua::ModuleHL7::put_object(m_lua_state, new somi::lua::HL7Container(message, false));
                num_results++;
            }
        }

        void operator()(const somi::data::object* dataset)
        {
            if (dataset)
            {
                somi::lua::ModuleDicom::put_object(m_lua_state, new somi::lua::DicomContainer(dataset, false));
                num_results++;
            }
        }

        lua_State* m_lua_state;
        unsigned int num_results;
    };

    DocumentToLuaVisitor visitor(L);

    OFCondition cond = state->data().get(folder,
        pos,
        [&visitor](somi::data::AutomationContainer::DataType& document)
        {
            std::visit(visitor, document);
        });

    if (cond.bad())
        return 0;

    return static_cast<int>(visitor.num_results);
}

static int Context_remove(lua_State* L)
{
    int argc = lua_gettop(L);

    const somi::lua::Context* state = somi::lua::Module::context(L);
    if (!state)
    {
        return luaL_error(L, "execution context is not available");
    }

    std::string folder = luaL_checkstdstring(L, 1);

    if (argc >= 2)
    {
        lua_Integer pos = luaL_checkinteger(L, 2);
        OFCondition cond = state->data().remove(folder, pos);
        if (cond.bad())
            return luaL_error(L,
                (std::string{ "failed to remove document " } + folder + "[" + std::to_string(pos) + "], " + cond.text())
                    .c_str());
    }
    else
    {
        OFCondition cond = state->data().remove(folder);
        if (cond.bad())
            return luaL_error(L, (std::string{ "failed to remove folder \"" } + folder + "\", " + cond.text()).c_str());
    }

    return 0;
}

/**
 * @brief NS.Context.put(doc, name[, pos])
 * @param doc       - Dicom, HL7, Json, string or integer
 * @param name      - string, documents folder name
 * @param pos       - integer, optional, document position in folder, default is 0
 * @return          - nothing, on error raises lua exception
 *
 * This function puts document to context folder
 */
static int Context_put(lua_State* L)
{
    int argc = lua_gettop(L);

    const somi::lua::Context* state = somi::lua::Module::context(L);
    if (!state)
    {
        return luaL_error(L, "execution context is not available");
    }

    lua_Integer pos = 0;
    std::string folder = luaL_checkstdstring(L, 2);

    if (argc >= 3)
    {
        pos = luaL_checkinteger(L, 3);
    }

    size_t folder_size = state->data().size(folder);
    if (pos < 0 || folder_size == 0 || static_cast<size_t>(pos) >= folder_size)
        return luaL_error(L,
            ("can't put document to position " + std::to_string(pos) + " into the folder \"" + folder + "\", size "
                + std::to_string(folder_size))
                .c_str());

    int d_type = lua_type(L, 1);

    if (somi::lua::ModuleDicom::is_dicom_object(L, 1))
    {
        const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 1);
        if (mo == nullptr)
        {
            return luaL_error(L, "unable to get DICOM object");
        }
        if (mo->object() == nullptr)
        {
            return luaL_error(L, "read only DICOM object");
        }
        OFCondition cond = state->data().replace(std::make_unique<somi::data::object>(std::move(*(mo->object()))), folder, pos);
        if (cond.bad())
            return luaL_error(L, cond.text());
    }
    else if (somi::lua::ModuleHL7::is_hl7_object(L, 1))
    {
        const somi::lua::HL7Container* mc = somi::lua::ModuleHL7::get_object(L, 1);
        if (mc == nullptr)
        {
            return luaL_error(L, "unable to get HL7 object");
        }
        if (mc->message() == nullptr)
        {
            return luaL_error(L, "read only HL7 object");
        }
        OFCondition cond
            = state->data().replace(std::make_unique<somi::hl7::Message>(std::move(*(mc->message()))), folder, pos);
        if (cond.bad())
            return luaL_error(L, cond.text());
    }
    else if (somi::lua::ModuleJson::is_json_object(L, 1))
    {
        Json::Value json = somi::lua::ModuleJson::get_object(L, 1);
        if (json.isNull())
        {
            return luaL_error(L, "unable to get JSON object");
        }
        OFCondition cond = state->data().replace(std::move(json), folder, pos);
        if (cond.bad())
            return luaL_error(L, cond.text());
    }
    else if (d_type == LUA_TSTRING)
    {
        std::string str = luaL_checkstdstring(L, 1);
        OFCondition cond = state->data().replace(std::move(str), folder, pos);
        if (cond.bad())
            return luaL_error(L, cond.text());
    }
    else if (d_type == LUA_TNUMBER)
    {
        lua_Integer i = luaL_checkinteger(L, 1);
        OFCondition cond = state->data().replace(static_cast<int>(i), folder, pos);
        if (cond.bad())
            return luaL_error(L, cond.text());
    }
    else
    {
        return luaL_error(L, (std::string{ "unsupported document type " } + lua_typename(L, d_type)).c_str());
    }

    return 0;
}

static int Context_insert(lua_State* L)
{
    int argc = lua_gettop(L);

    const somi::lua::Context* state = somi::lua::Module::context(L);
    if (!state)
    {
        return luaL_error(L, "execution context is not available");
    }

    lua_Integer pos = -1;
    std::string folder = luaL_checkstdstring(L, 2);

    if (argc >= 3)
    {
        pos = luaL_checkinteger(L, 3);
    }

    size_t folder_size = state->data().size(folder);
    if (pos >= 0 && static_cast<size_t>(pos) > folder_size)
        return luaL_error(L,
            ("can't insert document to position " + std::to_string(pos) + " into the folder \"" + folder + "\", size "
                + std::to_string(folder_size))
                .c_str());

    int d_type = lua_type(L, 1);

    if (somi::lua::ModuleDicom::is_dicom_object(L, 1))
    {
        const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 1);
        if (mo == nullptr)
        {
            return luaL_error(L, "unable to get DICOM object");
        }
        if (mo->object() == nullptr)
            return luaL_error(L, "read only DICOM object");

        OFCondition cond = state->data().insert(std::make_unique<somi::data::object>(std::move(*(mo->object()))), folder, pos);
        if (cond.bad())
            return luaL_error(L, cond.text());
    }
    else if (somi::lua::ModuleHL7::is_hl7_object(L, 1))
    {
        const somi::lua::HL7Container* mc = somi::lua::ModuleHL7::get_object(L, 1);
        if (mc == nullptr)
        {
            return luaL_error(L, "unable to get HL7 object");
        }
        if (mc->message() == nullptr)
            return luaL_error(L, "read only HL7 object");
        OFCondition cond = state->data().insert(std::make_unique<somi::hl7::Message>(std::move(*(mc->message()))), folder, pos);
        if (cond.bad())
            return luaL_error(L, cond.text());
    }
    else if (somi::lua::ModuleJson::is_json_object(L, 1))
    {
        Json::Value json = somi::lua::ModuleJson::get_object(L, 1);
        if (json.isNull())
        {
            return luaL_error(L, "unable to get JSON object");
        }
        OFCondition cond = state->data().insert(std::move(json), folder, pos);
        if (cond.bad())
            return luaL_error(L, cond.text());
    }
    else if (d_type == LUA_TSTRING)
    {
        std::string str = luaL_checkstdstring(L, 1);
        OFCondition cond = state->data().insert(std::move(str), folder, pos);
        if (cond.bad())
            return luaL_error(L, cond.text());
    }
    else if (d_type == LUA_TNUMBER)
    {
        lua_Integer i = luaL_checkinteger(L, 1);
        OFCondition cond = state->data().insert(static_cast<int>(i), folder, pos);
        if (cond.bad())
            return luaL_error(L, cond.text());
    }
    else
    {
        return luaL_error(L, (std::string{ "unsupported document type " } + lua_typename(L, d_type)).c_str());
    }

    return 0;
}
