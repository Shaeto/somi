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
#include <somi/scripting/module.h>
#include <vector>

#include "lua.h"

namespace somi
{

namespace lua
{
class Context;

ModuleFunctor::ModuleFunctor(lua_CFunction p_func)
{
    m_type = LUA_TFUNCTION;
    m_func = reinterpret_cast<void*>(p_func);
}

ModuleFunctor::ModuleFunctor(void* p_func)
{
    m_type = LUA_TLIGHTUSERDATA;
    m_func = reinterpret_cast<void*>(p_func);
}

int ModuleFunctor::typeOf() const
{
    return m_type;
}

lua_CFunction ModuleFunctor::func() const
{
    return (lua_CFunction) m_func;
}

void* ModuleFunctor::lightuserdata() const
{
    return m_func;
}

Module::Module()
{
}

Module::~Module()
{
}

const std::vector<Module::method>& Module::class_methods() const
{
    return m_class_methods;
}

const std::vector<Module::method>& Module::meta_methods() const
{
    return m_meta_methods;
}

const std::vector<Module::method>& Module::glob_methods() const
{
    return m_glob_methods;
}

// machine interpreter
Interpreter* Module::interpreter(lua_State* l)
{
    return Interpreter::lua_to_interpreter(l);
}

Context* Module::context(lua_State* l)
{
    return Interpreter::lua_to_context(l);
}

}
}