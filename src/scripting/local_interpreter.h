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
