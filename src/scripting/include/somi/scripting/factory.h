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

#ifndef NSSOMI_LUA_FACTORY_H
#define NSSOMI_LUA_FACTORY_H

#include <somi/interface/scripting.h>
#include <somi/scripting/interpreter.h>
#include <somi/scripting/module.h>
#include <stdint.h>
#include <list>
#include <memory>
#include <utility>

struct lua_State;
class SomiLogger;

namespace somi
{

namespace lua
{
class Interpreter;

class Factory : public IInterpreterCreator
{
public:
    Factory(std::list<std::unique_ptr<Module>>&& modules) : m_modules(std::move(modules)), m_stdout_enabled(false)
    {
    }

    std::unique_ptr<Interpreter> allocate(const SomiLogger* logger = nullptr, uint64_t cid = 0) override = 0;

    virtual void free(lua_State* vm) = 0;

    ~Factory() override = default;

    /** enable to copy print/log messages to the stdout buffer
     */
    void enableStdout(bool value)
    {
        m_stdout_enabled = value;
    }

protected:
    const std::list<std::unique_ptr<Module>>& modules() const
    {
        return m_modules;
    }

    /** возможность провести дополнительную настройку интерпретатора
     * после распределения VM
     */
    virtual void configure(Interpreter& inter) const;

private:
    /// list of registered modules
    std::list<std::unique_ptr<Module>> m_modules;

    /// create interpreters with possibility to append print/logs to stdout buffer
    bool m_stdout_enabled;
};

}
}
#endif
