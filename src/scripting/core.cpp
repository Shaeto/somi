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