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
