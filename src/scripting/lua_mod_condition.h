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

#ifndef NSSOMI_LUA_MODULE_CONDITION_H
#define NSSOMI_LUA_MODULE_CONDITION_H

#include <somi/scripting/lua.h>
#include <somi/scripting/module.h>
#include <string>

class SomiIPCMessengerInterface;

namespace somi
{

namespace lua
{

class Factory;

class ModuleCondition : public Module
{
public:
    ModuleCondition(somi::lua::Factory* inluaFactory = nullptr);

    std::vector<std::string> names() const override;

    static const char* CLASS_TYPE;

    somi::lua::Factory* const luaFactory = nullptr;
};

}
}
#endif
