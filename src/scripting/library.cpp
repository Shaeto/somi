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

#include <somi/scripting/library.h>
#include <somi/scripting/cached_factory.h>
#include <somi/scripting/factory.h>
#include <utility>

class SomiLogger;

namespace somi
{

namespace lua
{
class Module;

/// global definitions
static std::unique_ptr<somi::lua::Factory> g_factory;

void Init(const SomiLogger& logger, std::list<std::unique_ptr<Module>>&& modules)
{
    if (g_factory == nullptr)
    {
        g_factory = std::make_unique<somi::lua::CachedFactory>(logger, std::move(modules));
    }
}

void Free()
{
    g_factory.reset();
}

somi::lua::Factory* getFactory()
{
    return g_factory.get();
}

}
}
