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
namespace hl7
{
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

    somi::data::object* getDicom(const std::string& name) const;

    somi::data::object* getDicom(const std::string& name, bool can_create);

    somi::hl7::Message* getHL7(const std::string& name) const;

    somi::hl7::Message* getHL7(const std::string& name, bool can_create);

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

    const somi::dicom::Path& currentDicomPath() const
    {
        return m_cur_dicom_path;
    }

    somi::dicom::Path& currentDicomPath()
    {
        return m_cur_dicom_path;
    }

    // устанавливает DICOM путь активной операции модицикации данных
    somi::dicom::Path currentDicomPath(somi::dicom::Path path)
    {
        somi::dicom::Path curr_path = std::move(m_cur_dicom_path);
        m_cur_dicom_path = std::move(path);
        return curr_path;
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

    somi::dicom::Path m_cur_dicom_path;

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