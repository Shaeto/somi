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

#ifndef NSSOMI_LUA_MODULE_LOADER_H
#define NSSOMI_LUA_MODULE_LOADER_H

#include <somi/scripting/lua.h>
#include <somi/scripting/module.h>
#include <memory>
#include <string>

#include "lua.h"

namespace somi
{

namespace lua
{

class Registry;

class ModuleLoader : public Module
{
public:
    ModuleLoader(std::shared_ptr<somi::lua::Registry> registry);

    std::vector<std::string> names() const override;

    Registry* registry() const;

public:
    static const char* CLASS_TYPE;

protected:
    void onRegister(lua_State* l) const override;

private:
    std::shared_ptr<somi::lua::Registry> m_registry;
};

}
}
#endif
