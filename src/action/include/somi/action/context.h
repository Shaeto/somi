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

#ifndef NSSOMI_ACTION_CONTEXT_H
#define NSSOMI_ACTION_CONTEXT_H

#include <somi/data/context.h>
#include <somi/data/container.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <functional>
#include <string>

#include "json/value.h"

class DcmDataset;
class SomiLogger;
class SomiIPCMessengerInterface;


namespace somi
{
namespace data
{
class KeyValues;
class AutoSequences;
class AutomationContainer;
class object;
}
namespace lua
{
class Factory;
}
}

namespace somi
{
namespace hl7 {
class Message;
}  // namespace hl7

namespace action
{

typedef std::function<OFCondition(const std::string& storage_name, const std::string& instance_uid, DcmDataset& dset)>
    Function_UPS_NCREATE;

typedef std::function<OFCondition(const std::string& storage_name, const std::string& instance_uid, DcmDataset& dset)>
    Function_UPS_NSET;

typedef std::function<OFCondition(const std::string& storage_name, const std::string& instance_uid)> Function_UPS_NDELETE;

class Context : public somi::data::Context
{
public:
    Context()
    : somi::data::Context(nullptr)
    , m_logger(nullptr)
    , m_luaFactory(nullptr)
    , m_keyValues(nullptr)
    , m_seqs(nullptr)
    , m_messenger(nullptr)
    {
    }

    Context(somi::data::AutomationContainer* data,
        SomiLogger* logger,
        somi::lua::Factory* luaFactory,
        somi::data::KeyValues* keyValues,
        somi::data::AutoSequences* seqs,
        SomiIPCMessengerInterface* messenger)
    : somi::data::Context(data)
    , m_defDicomDocumentName("dicom")
    , m_defHL7DocumentName("hl7")
    {
        m_logger = logger;
        m_luaFactory = luaFactory;
        m_keyValues = keyValues;
        m_seqs = seqs;
        m_messenger = messenger;
    }

    somi::lua::Factory* luaFactory() const
    {
        return m_luaFactory;
    }

    SomiLogger* logger() const
    {
        return m_logger;
    }

    somi::data::KeyValues* keyValues() const
    {
        return m_keyValues;
    }

    somi::data::AutoSequences* autoSequences() const
    {
        return m_seqs;
    }

    SomiIPCMessengerInterface* messenger()
    {
        return m_messenger;
    }

    somi::data::object* getDicom(std::string name) const;

    somi::data::object* getDicom(std::string name, bool can_create);

    somi::hl7::Message* getHL7(std::string name) const;

    somi::hl7::Message* getHL7(std::string name, bool can_create);

    const std::string& defDicomDocumentName() const
    {
        return m_defDicomDocumentName;
    }

    void defDicomDocumentName(const std::string& name)
    {
        if (name.length() == 0)
            return;
        m_defDicomDocumentName = name;
    }

    const std::string& defHL7DocumentName() const
    {
        return m_defHL7DocumentName;
    }

    void defHL7DocumentName(const std::string& name)
    {
        if (name.length() == 0)
            return;
        m_defHL7DocumentName = name;
    }

    uint64_t cid() const
    {
        return m_cid;
    }

    void cid(uint64_t cid)
    {
        m_cid = cid;
    }

    OFCondition read(const Json::Value& ctx) const;
    OFCondition read(const std::string& ctx) const;

    OFCondition store(Json::Value& ctx) const;
    OFCondition store(std::string& ctx, bool compact) const;

    std::string toString(bool compact) const;

    // external action handlers
    Context& action_ups_ncreate(Function_UPS_NCREATE f)
    {
        m_funcUPS_NCREATE = f;
        return *this;
    }

    Function_UPS_NCREATE action_ups_ncreate() const
    {
        return m_funcUPS_NCREATE;
    }

    Context& action_ups_nset(Function_UPS_NSET f)
    {
        m_funcUPS_NSET = f;
        return *this;
    }

    Function_UPS_NSET action_ups_nset() const
    {
        return m_funcUPS_NSET;
    }


    Context& action_ups_ndelete(Function_UPS_NDELETE f)
    {
        m_funcUPS_NDELETE = f;
        return *this;
    }

    Function_UPS_NDELETE action_ups_ndelete() const
    {
        return m_funcUPS_NDELETE;
    }

protected:
private:
    mutable SomiLogger* m_logger;
    mutable somi::lua::Factory* m_luaFactory;
    somi::data::KeyValues* m_keyValues;
    somi::data::AutoSequences* m_seqs;
    SomiIPCMessengerInterface* m_messenger;

    uint64_t m_cid = 0;

    std::string m_defDicomDocumentName;
    std::string m_defHL7DocumentName;

    // external action handlers
    Function_UPS_NCREATE m_funcUPS_NCREATE;
    Function_UPS_NSET m_funcUPS_NSET;
    Function_UPS_NDELETE m_funcUPS_NDELETE;
};

}
}
#endif