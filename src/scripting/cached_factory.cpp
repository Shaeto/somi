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