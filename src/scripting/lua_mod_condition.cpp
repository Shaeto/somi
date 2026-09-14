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

#include "lua_mod_condition.h"

#include <somi/scripting/interpreter.h>
#include <somi/conditions/interpreter.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <time.h>
#include <somi/conditions/context.h>
#include <somi/data/container.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <exception>
#include <vector>

#include "lua_utils.h"
#include "lua_mod_dicom.h"
#include "lua_mod_hl7.h"
#include "lauxlib.h"
#include "lua.h"

namespace somi {
namespace data {
class object;
}  // namespace data
namespace hl7 {
class Message;
}  // namespace hl7
}  // namespace somi

static int Condition_eval(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleCondition::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".Condition";

ModuleCondition::ModuleCondition(somi::lua::Factory* inluaFactory) : luaFactory{ inluaFactory }
{
    m_class_methods = { { "eval", Condition_eval } };
}

std::vector<std::string> ModuleCondition::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Condition" };
}

}
}

// internal function
static bool _check_sources_base(lua_State* L, int index, const somi::data::object*& dcm, const somi::hl7::Message*& hl7)
{
    const somi::lua::DicomContainer* moSrc = somi::lua::ModuleDicom::get_object(L, index);
    if (moSrc)
    {
        dcm = moSrc->cobject();
        return true;
    }

    const somi::lua::HL7Container* hl7Src = somi::lua::ModuleHL7::get_object(L, index);
    if (hl7Src)
    {
        hl7 = hl7Src->cmessage();
        return true;
    }

    return false;
}

static void _check_sources(lua_State* L, int index, const somi::data::object*& dcm, const somi::hl7::Message*& hl7)
{
    // const somi::data::object* moSrc = somi::lua::ModuleDicom::get_object(L, index);

    if (!_check_sources_base(L, index, dcm, hl7))
    {
        // try to get data from table (or some other userdata)
        int t = lua_type(L, index);
        if (t == LUA_TTABLE || t == LUA_TUSERDATA)
        {
            lua_pushstring(L, "dicom");
            lua_gettable(L, index);
            _check_sources_base(L, -1, dcm, hl7);
            lua_pop(L, 1);

            lua_pushstring(L, "hl7");
            lua_gettable(L, index);
            _check_sources_base(L, -1, dcm, hl7);
            lua_pop(L, 1);
        }
    }
}

/**
 * @brief NS.Condition.eval(ctx, condition)
 * @param ctx       - sources objects - dicom, hl7, or table which contains "dicom", "hl7", "fhir"
 * @param condition - string, condition string
 * @return true or false
 *
 * This function eval condition in current task context. In case of error it raise lua error
 */
static int Condition_eval(lua_State* L)
{
    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);
    if (!inter)
    {
        return luaL_error(L, "Can't get interpreter");
    }

    // get sources (contxt)
    const somi::data::object* dcm = nullptr;
    const somi::hl7::Message* hl7 = nullptr;
    _check_sources(L, 1, dcm, hl7);

    // get condition expression and create interpreter
    std::string condition = luaL_checkstdstring(L, 2);
    if (condition.empty())
    {
        return luaL_argerror(L, 1, "Condition string can't be empty");
    }

    try
    {
        somi::condition::Interpreter interpreter(condition);

        // eval condition
        int64_t timeUntilTruth = 0;
        time_t event_time = time(nullptr);
        time_t event_horizon = event_time + 31 * 24 * 60 * 60;

        somi::data::AutomationContainer data;
        if (dcm)
            data.insert(dcm, "dicom", -1);
        if (hl7)
            data.insert(hl7, "hl7", -1);

        somi::condition::Context context(&data, event_time, event_horizon, inter->logger());

        // dcm, hl7,
        OFCondition rc = interpreter.solve(context, timeUntilTruth);
        if (rc.bad())
        {
            return luaL_error(L, "Failed to eval condition: %s", rc.text());
        }
        lua_pushboolean(L, (timeUntilTruth == 0));
        return 1;
    }
    catch (const std::exception& e)
    {
        return luaL_error(L, "Failed to compile the condition expression: %s", e.what());
    }
    return luaL_error(L, "Never say never");
}
