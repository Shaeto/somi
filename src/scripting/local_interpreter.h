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

#ifndef NSSOMI_LUA_LOCAL_INTERPRETER_H
#define NSSOMI_LUA_LOCAL_INTERPRETER_H

#include <somi/scripting/interpreter.h>
#include <somi/scripting/factory.h>
#include <somi/logfactory.h>

struct lua_State;

namespace somi
{

namespace lua
{
class Factory;

class LocalInterpreter : public Interpreter, public SomiLogger
{
public:
    LocalInterpreter(Factory& factory, lua_State* vm) : Interpreter(vm), m_factory(factory)
    {
    }

    ~LocalInterpreter() override;

    SomiLogger* logger() override;

protected:
private:
    Factory& m_factory;
};

}
}
#endif
