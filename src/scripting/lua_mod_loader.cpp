/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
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
