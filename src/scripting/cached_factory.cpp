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

#include <somi/scripting/cached_factory.h>
#include <somi/scripting/factory.h>
#include <somi/scripting/interpreter.h>
#include <utility>

#include "local_interpreter.h"

struct lua_State;

namespace somi
{

namespace lua
{
class Module;

CachedFactory::CachedFactory(const SomiLogger& logger, std::list<std::unique_ptr<Module>>&& modules)
: Factory(std::move(modules))
, SomiLogger(logger)
{
}

std::unique_ptr<Interpreter> CachedFactory::allocate(const SomiLogger* logger, uint64_t cid)
{
    lua_State* vm = Interpreter::openState();

    if (!vm)
        return nullptr;

    auto inter = std::make_unique<LocalInterpreter>(*this, vm);
    if (inter == nullptr)
        return inter;

    configure(*inter);

    if (logger)
    {
        logger->chainLog(*inter);
    }
    else
        chainLog(*inter);

    if (cid)
        inter->setLogChainId(cid);

    for (const auto& m : modules())
    {
        if (m.get())
            inter->addModule(*m.get());
    }

    return inter;
}

void CachedFactory::setLogStorage(SomiLogStorageInterface* log)
{
    SomiLogger::setLogStorage(log);
}

void CachedFactory::setLogFilter(enum_somiLogLevel filter)
{
    SomiLogger::setLogFilter(filter);
}

void CachedFactory::free(lua_State* vm)
{
    Interpreter::closeState(vm);
}

}
}