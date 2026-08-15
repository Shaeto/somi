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
