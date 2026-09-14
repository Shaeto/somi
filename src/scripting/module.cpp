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