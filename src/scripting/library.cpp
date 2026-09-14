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
