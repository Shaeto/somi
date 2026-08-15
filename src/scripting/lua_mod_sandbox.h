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

#ifndef NSSOMI_LUA_MODULE_SANDBOX_H
#define NSSOMI_LUA_MODULE_SANDBOX_H

#include <somi/scripting/lua.h>
#include <somi/scripting/module.h>
#include <string>

#include "lua.h"

namespace somi
{

namespace lua
{

class ModuleSandbox : public Module
{
public:
    ModuleSandbox(std::string sandbox_path);

    std::vector<std::string> names() const override;

    const std::string& getSandboxPath() const
    {
        return m_sandbox_path;
    }

public:
    static const char* CLASS_TYPE;

protected:
    void onRegister(lua_State* l) const override;

private:
    /// safe path allowed for lua i/o
    std::string m_sandbox_path;
};

}
}
#endif
