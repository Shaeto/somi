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

#include <somi/scripting/core.h>
#include <somi/scripting/module.h>

#include "lua_mod_crypto.h"
#include "lua_mod_dicom.h"
#include "lua_mod_hl7.h"
#include "lua_mod_kv.h"
#include "lua_mod_sequence.h"
#include "lua_mod_udt.h"
#include "lua_mod_log.h"
#include "lua_mod_sandbox.h"
#include "lua_mod_ocr.h"
#include "lua_mod_conversion.h"
#include "lua_mod_iconv.h"
#include "lua_mod_loader.h"
#include "lua_mod_print_to_log.h"
#include "lua_mod_json.h"
#include "lua_mod_machine.h"
#include "lua_mod_utils.h"
#include "lua_mod_condition.h"
#include "lua_mod_automation.h"
#include "lua_mod_context.h"

namespace somi
{

namespace lua
{

std::list<std::unique_ptr<Module>> CoreScriptingModules(
    std::shared_ptr<somi::lua::Registry> registry, std::string sandbox_path, bool capture_print)
{
    std::list<std::unique_ptr<Module>> r;

    // execution safety
    r.push_back(std::make_unique<ModuleSandbox>(sandbox_path));

    if (capture_print) {
        // redirect print
        r.push_back(std::make_unique<ModulePrintToLog>());
    }
    // user and standard modules loader (from router environment)
    r.push_back(std::make_unique<ModuleLoader>(registry));

    r.push_back(std::make_unique<ModuleCrypto>());
    r.push_back(std::make_unique<ModuleDicom>());
    r.push_back(std::make_unique<ModuleHL7>());
    r.push_back(std::make_unique<ModuleKeyValue>());
    r.push_back(std::make_unique<ModuleSequence>());
    r.push_back(std::make_unique<ModuleUDT>());
    r.push_back(std::make_unique<ModuleLog>());
    r.push_back(std::make_unique<ModuleOCR>());
    r.push_back(std::make_unique<ModuleConversion>());
    r.push_back(std::make_unique<ModuleIconv>());
    r.push_back(std::make_unique<ModuleJson>());
    r.push_back(std::make_unique<ModuleMachine>());
    r.push_back(std::make_unique<ModuleUtils>());
    r.push_back(std::make_unique<ModuleCondition>());
    r.push_back(std::make_unique<ModuleAutomation>());
    r.push_back(std::make_unique<ModuleContext>());

    return r;
}

}
}