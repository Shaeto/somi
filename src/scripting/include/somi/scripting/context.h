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

#ifndef NSSOMI_LUA_CONTEXT_H
#define NSSOMI_LUA_CONTEXT_H

#include <json/value.h>
#include <somi/interface/machine.h>
#include <somi/data/context.h>
#include <somi/data/container.h>
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>

class OFCondition;
class SomiLogStorageFactory;
namespace Json {
class Value;
}  // namespace Json

namespace somi
{
namespace data
{
class KeyValues;
class AutoSequences;
class AutomationContainer;
}

namespace net
{
class DicomAddressResolver;
class HL7AddressResolver;
class AddressResolver;
}
}

class SomiIPCMessengerInterface;

namespace somi
{
class IMachine;

namespace lua
{

class Factory;

class Context : public somi::data::Context
{
public:
    Context(somi::data::AutomationContainer* data,
        somi::lua::Factory* lua = nullptr,
        SomiLogStorageFactory* logFac = nullptr,
        somi::data::KeyValues* keyValues = nullptr,
        somi::data::AutoSequences* seqs = nullptr,
        somi::IMachine* mach = nullptr,
        SomiIPCMessengerInterface* ipc = nullptr,
        somi::net::AddressResolver* ldr = nullptr,
        somi::net::AddressResolver* rdr = nullptr,
        somi::net::AddressResolver* lhr = nullptr,
        somi::net::AddressResolver* rhr = nullptr)
    : somi::data::Context(data)
    , luaFactory{ lua }
    , logFactory{ logFac }
    , cacheKeyValue{ keyValues }
    , sequences{ seqs }
    , machine{ mach }
    , messenger{ ipc }
    , localDicomResolver{ ldr }
    , remoteDicomResolver{ rdr }
    , localHL7Resolver{ lhr }
    , remoteHL7Resolver{ rhr }
    {
    }

    OFCondition store(Json::Value& state) const;

    OFCondition pushStringToStack(std::string&& str) const;
    OFCondition popStringFromStack(std::string& str) const;

    ~Context() override
    {
    }

    somi::lua::Factory* const luaFactory = nullptr;
    SomiLogStorageFactory* const logFactory = nullptr;
    somi::data::KeyValues* const cacheKeyValue = nullptr;
    somi::data::AutoSequences* const sequences = nullptr;
    somi::IMachine* machine = nullptr;
    SomiIPCMessengerInterface* const messenger = nullptr;
    somi::net::AddressResolver* const localDicomResolver = nullptr;
    somi::net::AddressResolver* const remoteDicomResolver = nullptr;
    somi::net::AddressResolver* const localHL7Resolver = nullptr;
    somi::net::AddressResolver* const remoteHL7Resolver = nullptr;

protected:
private:
};

}
}
#endif