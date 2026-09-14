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

#ifndef NSSOMI_LUA_MODULE_JSON_H
#define NSSOMI_LUA_MODULE_JSON_H

#include <somi/scripting/lua.h>
#include <somi/scripting/module.h>
#include <json/value.h>
#include <string>

#include "lua.h"

namespace somi
{

namespace lua
{

class ModuleJson : public Module
{
public:
    ModuleJson();

    std::vector<std::string> names() const override;

    static bool is_json_object(lua_State* state, int index);
    static Json::Value get_object(lua_State* state, int index);
    static void put_object(lua_State* state, const Json::Value& json);

public:
    static const char* CLASS_TYPE;

private:
    void onRegister(lua_State* l) const override;
};

}
}
#endif
