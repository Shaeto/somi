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

#include <somi/scripting/interpreter.h>
#include <somi/scripting/registry.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <vector>

#include "lua_mod_loader.h"
#include "lua_utils.h"
#include "lauxlib.h"

static int NovsysModuleLoader(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleLoader::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE "._Loader";

ModuleLoader::ModuleLoader(std::shared_ptr<somi::lua::Registry> registry) : m_registry(registry)
{
}

std::vector<std::string> ModuleLoader::names() const
{
    return { ModuleLoader::CLASS_TYPE };
}

Registry* ModuleLoader::registry() const
{
    return m_registry.get();
}

void ModuleLoader::onRegister(lua_State* l) const
{
    lua_getglobal(l, "package");  // push "package"
#if LUA_VERSION_NUM < 502
    lua_getfield(l, -1, "loaders");  // push "package.loaders"
#else
    lua_getfield(l, -1, "searchers");  // push "package.searchers"
#endif

    lua_Integer e = aux_getn(l, -1) + 1; /* first empty element */

    // register somi specific loader
    lua_pushcfunction(l, NovsysModuleLoader);
    lua_rawseti(l, -2, e);
    lua_pop(l, 2);
}

}
}

static int NovsysModuleLoader(lua_State* L)
{
    std::string module = luaL_checkstdstring(L, 1);

    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

    if (inter)
    {
        // pseudo rtti
        const somi::lua::ModuleLoader* this_mod
            = reinterpret_cast<const somi::lua::ModuleLoader*>(inter->getModule(somi::lua::ModuleLoader::CLASS_TYPE));
        if (this_mod)
        {
            auto registry = this_mod->registry();
            if (registry)
            {
                OFCondition cond = registry->loadScript(*inter, module);

                if (cond.bad())
                {
                    return luaL_error(L, "error loading module '%s': %s", module.c_str(), cond.text());
                }
                lua_pushlstring(L, module.c_str(), module.length());
                return 2;
            }
        }
    }

    // module is not found, give a chance to the next loader

    return 1;
}
