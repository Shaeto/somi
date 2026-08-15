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

#include <somi/scripting/net.h>
#include <somi/scripting/module.h>

#include "lua_mod_dcm_network.h"
#include "lua_mod_dcm_queue.h"
#include "lua_mod_hl7_queue.h"
#include "lua_mod_ipc.h"

namespace somi
{

namespace lua
{

std::list<std::unique_ptr<Module>> NetworkScriptingModules()
{
    std::list<std::unique_ptr<Module>> r;

    r.push_back(std::make_unique<ModuleDicomNetwork>());
    r.push_back(std::make_unique<ModuleDicomQueue>());
    r.push_back(std::make_unique<ModuleHL7Queue>());
    r.push_back(std::make_unique<ModuleIPC>());

    return r;
}

}
}