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
