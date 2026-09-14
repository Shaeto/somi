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

#ifndef NSSOMI_LUA_MODULE_H
#define NSSOMI_LUA_MODULE_H

#include <memory>
#include <string>
#include <list>
#include <vector>

struct lua_State;

extern "C" {
    using lua_CFunction = int (*)(lua_State* L);
}

namespace somi
{

namespace lua
{

class Interpreter;
class Context;

class ModuleFunctor
{
public:
    ModuleFunctor(lua_CFunction p_func);

    ModuleFunctor(void *p_func);

    int typeOf() const;

    lua_CFunction func() const;

    void *lightuserdata() const;
private:
    int m_type;
    void *m_func;
};

class Module
{
    friend class Interpreter;
public:
    struct method
    {
        std::string name;
        ModuleFunctor func;
    };
    // get access to the interpreter instance
    static Interpreter* interpreter(lua_State *l);

    // get access to the interpreter machine state
    static Context* context(lua_State *l);

public:
    Module();

    // get list of the module names (like NS.Example)
    virtual std::vector<std::string> names() const = 0;

    // get list of the module global functions
    const std::vector<Module::method>& glob_methods() const;

    // get list of the module class methods (like NS.Example.test())
    const std::vector<Module::method>& class_methods() const;

    // get list of the module meta methods (like dcmIn:test())
    const std::vector<Module::method>& meta_methods() const;

    virtual ~Module();

    // call during module registration, you can do there something special
    virtual void onRegister([[maybe_unused]] lua_State *l) const { };

protected:
    std::vector<Module::method> m_glob_methods;
    std::vector<Module::method> m_class_methods;
    std::vector<Module::method> m_meta_methods;
};

}
}
#endif
