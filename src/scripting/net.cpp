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