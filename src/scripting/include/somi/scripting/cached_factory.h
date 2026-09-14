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

#ifndef NSSOMI_LUA_CACHED_FACTORY_H
#define NSSOMI_LUA_CACHED_FACTORY_H

#include <somi/scripting/interpreter.h>
#include <somi/scripting/factory.h>
#include <stdint.h>
#include <somi/logfactory.h>
#include <list>
#include <memory>

namespace somi
{

namespace lua
{
class Module;

class CachedFactory : public Factory, public SomiLogger
{
public:
    CachedFactory(const SomiLogger& logger, std::list<std::unique_ptr<Module>>&& modules);

    std::unique_ptr<Interpreter> allocate(const SomiLogger* logger, uint64_t cid) override;

    void setLogStorage(SomiLogStorageInterface* log) override;
    void setLogFilter(enum_somiLogLevel filter) override;

protected:
    void free(lua_State* vm) override;

private:
};

}
}
#endif
