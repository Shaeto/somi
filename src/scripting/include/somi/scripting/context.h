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