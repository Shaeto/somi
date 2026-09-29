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

#include <somi/action/context.h>
#include <somi/error.h>
#include <somi/action/error.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <somi/data/container.h>
#include <somi/dataobj.h>
#include <somi/hl7/message.h>
#include <exception>
#include <memory>
#include <utility>

#include "json/reader.h"
#include "json/writer.h"

namespace somi
{

namespace action
{

somi::data::object* Context::getDicom(const std::string& name) const
{
    const std::string& fname = name.length() ? name : m_defDicomDocumentName;
    somi::data::object* ptr = nullptr;
    data().get(fname,
        0,
        [&ptr](somi::data::object* p)
        {
            ptr = p;
        });
    return ptr;
}

somi::data::object* Context::getDicom(const std::string& name, bool can_create)
{
    const std::string& fname = name.length() ? name : m_defDicomDocumentName;
    auto dset = getDicom(fname);

    if (dset == nullptr && can_create)
    {
        auto new_dset = std::make_unique<somi::data::object>(new DcmFileFormat(), nullptr, true);
        if (new_dset != nullptr)
        {
            data().insert(std::move(new_dset), fname, 0);
            dset = getDicom(fname);
        }
    }

    return dset;
}

somi::hl7::Message* Context::getHL7(const std::string& name) const
{
    const std::string& fname = name.length() ? name : m_defHL7DocumentName;
    somi::hl7::Message* ptr = nullptr;
    data().get(fname,
        0,
        [&ptr](somi::hl7::Message* p)
        {
            ptr = p;
        });
    return ptr;
}

somi::hl7::Message* Context::getHL7(const std::string& name, bool can_create)
{
    const std::string& fname = name.length() ? name : m_defHL7DocumentName;
    auto msg = getHL7(fname);

    if (!msg && can_create)
    {
        auto new_msg = std::make_unique<somi::hl7::Message>();
        if (new_msg != nullptr)
        {
            data().insert(std::move(new_msg), fname, 0);
            msg = getHL7(fname);
        }
    }

    return msg;
}

OFCondition Context::read(const Json::Value& ctx) const
{
    if (!ctx.isObject())
    {
        return makeOFCondition(OFM_somitran, EAction_IllegalContext, OF_error, "object is expected");
    }

    OFCondition cond = EC_Normal;

    Json::Value json = ctx["data"];
    if (json != Json::nullValue)
    {
        cond = data().read(json);
        if (cond.bad())
        {
            return cond;
        }
    }

    return cond;
}

OFCondition Context::read(const std::string& ctx) const
{
    try
    {
        Json::Value root;
        Json::CharReaderBuilder builder;
        std::string errors;

        builder["collectComments"] = false;

        std::unique_ptr<Json::CharReader> reader(builder.newCharReader());

        if (!reader->parse(ctx.c_str(), ctx.c_str() + ctx.length(), &root, &errors))
        {
            return makeOFCondition(OFM_somitran, EAction_ContextReadFailed, OF_error, errors.c_str());
        }

        return read(root);
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(OFM_somiprops,
            EAction_ContextReadFailed,
            OF_error,
            (std::string("Failed to read context from string, ") + e.what()).c_str());
    }

    return EC_Normal;
}

OFCondition Context::store(Json::Value& ctx) const
{
    OFCondition cond = EC_Normal;

    ctx = Json::objectValue;
    // ctx["urn"] = somi::document::URN::ActionContext;

    Json::Value json = Json::objectValue;
    cond = data().store(json);
    if (cond.bad())
    {
        return cond;
    }
    ctx["data"] = std::move(json);

    return cond;
}

OFCondition Context::store(std::string& ctx, bool compact) const
{
    OFCondition cond = EC_Normal;

    try
    {
        Json::Value json;

        cond = store(json);

        if (cond.good())
        {
            Json::StreamWriterBuilder builder;
            builder["emitUTF8"] = true;
            if (compact)
                builder["indentation"] = "";
            ctx = Json::writeString(builder, json);
        }
    }
    catch (const std::exception& e)
    {
        cond = makeOFCondition(OFM_somitran, EAction_ContextStoreFailed, OF_error, e.what());
    }

    return cond;
}

std::string Context::toString(bool compact) const
{
    std::string data;
    store(data, compact);
    return data;
}

}
}