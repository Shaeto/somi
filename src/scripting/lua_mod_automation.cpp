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

#include "lua_mod_automation.h"

#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <vector>

#include "lauxlib.h"
#include "lua.h"

namespace somi {
namespace lua {
class Interpreter;
}  // namespace lua
}  // namespace somi
// #include "somi/transformations/action.h"



static int Automation_execute(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleAutomation::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".Automation";

ModuleAutomation::ModuleAutomation()
{
    m_class_methods = { { "execute", Automation_execute } };
}

std::vector<std::string> ModuleAutomation::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Automation" };
}

}
}

#if 0
// internal function
static void _check_destination(lua_State* L, int index, somi::action::Context& context)
{
    somi::data::object *moDst = somi::lua::ModuleDicom::get_object(L, index);
    if (moDst)
    {
        context.dcmOut(moDst);
    }
    else
    {
        somi::lua::HL7Container *hl7Dst = somi::lua::ModuleHL7::get_object(L, index);
        if (hl7Dst)
        {
            if (hl7Dst->message())
            {
                context.hl7Out(hl7Dst->message());
            }
            else
            {
                luaL_argerror(L, index, "Invalid HL7 message");
            }
        }
        else
        {
            if (lua_type(L, index) != LUA_TTABLE)
            {
                // json, fhir, csv?
                luaL_argerror(L, index, "Invalid destination param (dicom, hl7, table)");
            }
        }
    }
}

static bool _check_sources_base(lua_State* L, int index, somi::action::Context& context)
{
    somi::data::object *moSrc = somi::lua::ModuleDicom::get_object(L, index);

    if (moSrc)
    {
        context.dcmIn(moSrc);
        return true;
    }

    somi::lua::HL7Container *hl7Src = somi::lua::ModuleHL7::get_object(L, index);
    if (hl7Src)
    {
        if (hl7Src->message())
        {
            context.hl7In(hl7Src->message());
            context.cid(hl7Src->cid());
            return true;
        }
        else
        {
            return luaL_argerror(L, index, "Invalid HL7 message");
        }
    }

    return false;
}

static void _check_sources(lua_State* L, int index, somi::action::Context& context)
{
    somi::data::object *moSrc = somi::lua::ModuleDicom::get_object(L, index);

    if (!_check_sources_base(L, index, context))
    {
        // try to get data from table (or some other userdata)
        int t = lua_type(L, index);
        if (t == LUA_TTABLE || t == LUA_TUSERDATA)
        {
            lua_pushstring(L, "dicom");
            lua_gettable(L, index);
            _check_sources_base(L, -1, context);
            lua_pop(L, 1);

            lua_pushstring(L, "hl7");
            lua_gettable(L, index);
            _check_sources_base(L, -1, context);
            lua_pop(L, 1);
        }
    }
}

static bool _execute_action(Json::Value &a, somi::action::Context &context, SomiLogger &logger)
{
    if (!a.isObject())
    {
        logger.extVLOG(DELL_warning, NULL, 0, "Failed to execute action : Invalid format");
        return false;
    }

    try
    {
        // workaround for hl7 path
        if (a.isMember("actionSrcType") && a["actionSrcType"] == "hl7" &&
                a.isMember("actionSrcPath") && a["actionSrcPath"].isString())
        {
            std::string str{ a["actionSrcPath"].asString() };
            if (std::isalpha(str[0]))
            {
                str = std::string{ "1-" } + str;
            }
            if (str.length() > 2 && str[str.length() - 2] == '-' && str[str.length() - 1] == '0')
            {
                str.resize(str.length() - 2);
            }
            a["actionSrcPath"] = str;
        }

        if (a.isMember("actionDestType") && a["actionDestType"] == "hl7" &&
                a.isMember("actionDestPath") && a["actionDestPath"].isString())
        {
            std::string str{ a["actionDestPath"].asString() };
            if (std::isalpha(str[0]))
            {
                str = std::string{ "1-" } + str;
            }
            if (str.length() > 2 && str[str.length() - 2] == '-' && str[str.length() - 1] == '0')
            {
                str.resize(str.length() - 2);
            }
            a["actionDestPath"] = str;
        }

        somi::action::Action action{ logger, a };

        int delay_time = 0;
        std::string delay_name;
        std::string delay_ref_uid;

        somi::action::Action::actor_status bRet = action.execute(context, delay_name, delay_ref_uid, delay_time);

        if (bRet == somi::action::Action::actor_status::rasFailed)
        {
            logger.extVLOG(DELL_warning, NULL, 0, "Failed to execute action : %s", action.getId().c_str());
            return false;
        }
    }
    catch (const std::exception& e)
    {
        logger.extVLOG(DELL_warning, NULL, 0, "Failed to parse and create filter action record [%s]", e.what());
        return false;
    }
    return true;
}
#endif

/**
 * @brief NS.Automation.execute(dst, ctx, action)
 * @param dst    - dicom, hl7 (fhir, csv) object
 * @param ctx    - sources objects - dicom, hl7, or table which contains "dicom", "hl7", "fhir"
 * @param action - json object with action(s)
 * @return count of executed actions
 *
 * This function execute transformation actions
 */
static int Automation_execute(lua_State* L)
{
    // create context at first
    const somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);
    if (!inter)
        return luaL_error(L, "Can't get interpreter");

    // execute actions
    int res = 0;

#if 0
    auto state = somi::lua::Module::context(L);

    somi::action::Context context(
        state ? state->luaFactory : nullptr,
        state ? state->messenger : nullptr);

    // check arguments, it'll fill context ar raise LUA error
    _check_destination(L, 1, context);
    _check_sources(L, 2, context);

    // TODO refactor lua json and use check_object
    Json::Value actions = somi::lua::ModuleJson::get_object(L, 3);

    if (actions.isArray())
    {
        for (auto& a : actions)
        {
            if (_execute_action(a, context, *inter->logger()))
            {
                ++res;
            }
        }
    }
    else
    {
        if (_execute_action(actions, context, *inter->logger()))
        {
            ++res;
        }
    }

    // if dest is table so fill it from context map
    if (lua_type(L, 1) == LUA_TTABLE)
    {
        for (const auto& p : context.map)
        {
            lua_pushstdstring(L, p.first);
            lua_pushstdstring(L, p.second);
            lua_rawset(L, 1);
        }
    }
#endif
    // return count of successed executed actions
    lua_pushinteger(L, res);
    return 1;
}
