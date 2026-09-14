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

#include <somi/data/container.h>
#include <somi/error.h>
#include <somi/data/error.h>
#include <somi/documents/urn.h>
#include <somi/documents/json_data.h>
#include <somi/documents/json_storage.h>
#include <somi/dcmstdstrm.h>
#include <somi/dataobj.h>
#include <somi/representation/jsonreader.h>
#include <somi/representation/jsonwriter.h>
#include <somi/representation/xmlreader.h>
#include <somi/representation/dcmdumpreader.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <json/value.h>
#include <json/writer.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <time.h>
#include <somi/documents/content_type.h>
#include <somi/documents/data.h>
#include <somi/documents/document.h>
#include <somi/documents/meta.h>
#include <somi/hl7/message.h>
#include <algorithm>
#include <exception>
#include <iterator>
#include <sstream>
#include <utility>

#include "json/forwards.h"

namespace somi
{

namespace data
{

AutomationContainer::AutomationContainer()
{
}

OFCondition AutomationContainer::loadDocument(const Json::Value& json, DataType& doc) const
{
    if (!json.isObject())
    {
        return makeOFCondition(OFM_somidata, ESomiData_DocumentFailed, OF_error, "object is required");
    }

    const Json::Value& doc_urn = json["urn"];
    if (!doc_urn.isString())
    {
        return makeOFCondition(OFM_somidata, ESomiData_DocumentFailed, OF_error, ".urn node is wrong type");
    }

    std::string str_doc_urn = doc_urn.asString();
    if (str_doc_urn.empty())
    {
        return makeOFCondition(OFM_somiscript, ESomiData_DocumentFailed, OF_error, ".urn node is empty");
    }

    if (somi::document::URN::matches(somi::document::URN::DicomPart10, str_doc_urn))
    {
        somi::document::JSONObjectStorage storage(json);

        somi::document::Meta doc_meta;

        OFCondition cond = storage.getDocumentMeta(doc_meta);

        if (cond.bad())
        {
            return makeOFCondition(OFM_somiscript,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("document urn=") + str_doc_urn + " can not get meta: " + cond.text()).c_str());
        }

        std::string str_doc_mimeType = doc_meta.content_type().mime_type();

        if (str_doc_mimeType == "application/dicom")
        {
            std::unique_ptr<std::istream> strm;

            cond = storage.getDocumentStream(doc_meta, strm);
            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("DICOM document urn=") + str_doc_urn + ", failed to open: " + cond.text()).c_str());
            }

            std::unique_ptr<DcmFileFormat> fileformat = std::make_unique<DcmFileFormat>();
            SomiDcmStdInputStream dcm_strm(*strm);

            cond = fileformat->read(dcm_strm);

            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("DICOM document urn=") + str_doc_urn + ", failed to read: " + cond.text()).c_str());
            }

            doc = std::make_unique<somi::data::object>(fileformat.release(), nullptr, true);
        }
        else if (str_doc_mimeType == "application/dicom+json")
        {
            std::unique_ptr<std::istream> strm;

            cond = storage.getDocumentStream(doc_meta, strm);
            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("DICOM document urn=") + str_doc_urn + ", failed to open: " + cond.text()).c_str());
            }

            std::unique_ptr<DcmFileFormat> fileformat = std::make_unique<DcmFileFormat>();

            somi::repr::DicomJsonReader reader;
            E_TransferSyntax xfer;

            cond = reader.readJsonStream(*strm, *fileformat, xfer, true);

            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("DICOM document urn=") + str_doc_urn + ", failed to read: " + cond.text()).c_str());
            }

            doc = std::make_unique<somi::data::object>(fileformat.release(), nullptr, true);
        }
        else if (str_doc_mimeType == "application/dicom+xml")
        {
            std::unique_ptr<std::istream> strm;

            cond = storage.getDocumentStream(doc_meta, strm);
            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("DICOM document urn=") + str_doc_urn + ", failed to open: " + cond.text()).c_str());
            }

            std::unique_ptr<DcmFileFormat> fileformat = std::make_unique<DcmFileFormat>();

            somi::repr::DicomXmlReader reader;
            E_TransferSyntax xfer;

            cond = reader.readXmlStream(*strm, *fileformat, xfer, true, false, false, true);

            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("DICOM document urn=") + str_doc_urn + ", failed to read: " + cond.text()).c_str());
            }

            doc = std::make_unique<somi::data::object>(fileformat.release(), nullptr, true);
        }
        else if (str_doc_mimeType == "application/dicom+dump")
        {
            std::unique_ptr<std::istream> strm;

            cond = storage.getDocumentStream(str_doc_urn, strm);
            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("DICOM document urn=") + str_doc_urn + ", failed to open: " + cond.text()).c_str());
            }

            std::unique_ptr<DcmFileFormat> fileformat = std::make_unique<DcmFileFormat>();

            somi::repr::DicomDumpReader reader;
            E_TransferSyntax xfer;

            cond = reader.readDumpStream(*strm, *fileformat, xfer, true);

            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("DICOM document urn=") + str_doc_urn + ", failed to read: " + cond.text()).c_str());
            }

            doc = std::make_unique<somi::data::object>(fileformat.release(), nullptr, true);
        }
        else
        {
            return makeOFCondition(OFM_somidata,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("DICOM document urn=") + str_doc_urn + " unsupported .mimeType [" + str_doc_mimeType + "]")
                    .c_str());
        }
    }
    else if (somi::document::URN::matches(somi::document::URN::HL7Message, str_doc_urn))
    {
        somi::document::JSONObjectStorage storage(json);

        somi::document::Meta doc_meta;

        OFCondition cond = storage.getDocumentMeta(doc_meta);

        if (cond.bad())
        {
            return makeOFCondition(OFM_somiscript,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("document urn=") + str_doc_urn + " can not get meta: " + cond.text()).c_str());
        }

        if (!somi::document::URN::matches(somi::document::URN::HL7Message, doc_meta.urn()))
        {
            return makeOFCondition(OFM_somiscript,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("document urn=") + str_doc_urn + " has wrong type " + doc_meta.urn()).c_str());
        }

        std::string str_doc_mimeType = doc_meta.content_type().mime_type();

        if (str_doc_mimeType == "application/hl7-v2")
        {
            std::unique_ptr<std::istream> strm;

            cond = storage.getDocumentStream(str_doc_urn, strm);
            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("HL7 document urn=") + str_doc_urn + ", failed to open: " + cond.text()).c_str());
            }

            try
            {
                doc = std::make_unique<somi::hl7::Message>(*strm.get());
            }
            catch (const std::exception& e)
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("HL7 document urn=") + str_doc_urn + ", failed to parse HL7 message: " + e.what()).c_str());
            }
        }
        else
        {
            return makeOFCondition(OFM_somidata,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("HL7 document urn=") + str_doc_urn + " unsupported .mimeType [" + str_doc_mimeType + "]").c_str());
        }
    }
    else if (somi::document::URN::matches(somi::document::URN::String, str_doc_urn))
    {
        somi::document::JSONObjectStorage storage(json);

        somi::document::Meta doc_meta;

        OFCondition cond = storage.getDocumentMeta(doc_meta);

        if (cond.bad())
        {
            return makeOFCondition(OFM_somiscript,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("document urn=") + str_doc_urn + " can not get meta: " + cond.text()).c_str());
        }

        if (!somi::document::URN::matches(somi::document::URN::String, doc_meta.urn()))
        {
            return makeOFCondition(OFM_somiscript,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("document urn=") + str_doc_urn + " has wrong type " + doc_meta.urn()).c_str());
        }

        std::string str_doc_mimeType = doc_meta.content_type().mime_type();

        if (str_doc_mimeType == "text/plain")
        {
            std::unique_ptr<std::istream> strm;

            cond = storage.getDocumentStream(str_doc_urn, strm);
            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("STRING document urn=") + str_doc_urn + ", failed to open: " + cond.text()).c_str());
            }

            try
            {
                doc = std::string((std::istreambuf_iterator<char>(*strm)), std::istreambuf_iterator<char>());
            }
            catch (const std::exception& e)
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("STRING document urn=") + str_doc_urn + ", failed to parse STRING: " + e.what()).c_str());
            }
        }
        else
        {
            return makeOFCondition(OFM_somidata,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("STRING document urn=") + str_doc_urn + " unsupported .mimeType [" + str_doc_mimeType + "]")
                    .c_str());
        }
    }
    else if (somi::document::URN::matches(somi::document::URN::Integer, str_doc_urn))
    {
        somi::document::JSONObjectStorage storage(json);

        somi::document::Meta doc_meta;

        OFCondition cond = storage.getDocumentMeta(doc_meta);

        if (cond.bad())
        {
            return makeOFCondition(OFM_somiscript,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("document urn=") + str_doc_urn + " can not get meta: " + cond.text()).c_str());
        }

        if (!somi::document::URN::matches(somi::document::URN::Integer, doc_meta.urn()))
        {
            return makeOFCondition(OFM_somiscript,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("document urn=") + str_doc_urn + " has wrong type " + doc_meta.urn()).c_str());
        }

        std::string str_doc_mimeType = doc_meta.content_type().mime_type();

        if (str_doc_mimeType == "text/plain")
        {
            std::unique_ptr<std::istream> strm;

            cond = storage.getDocumentStream(str_doc_urn, strm);
            if (cond.bad())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("INTEGER document urn=") + str_doc_urn + ", failed to open: " + cond.text()).c_str());
            }

            try
            {
                std::string content((std::istreambuf_iterator<char>(*strm)), std::istreambuf_iterator<char>());
                doc = static_cast<int>(std::stoll(content));
            }
            catch (const std::exception& e)
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string("INT document urn=") + str_doc_urn + ", failed to parse INTEGER: " + e.what()).c_str());
            }
        }
        else
        {
            return makeOFCondition(OFM_somidata,
                ESomiData_DocumentFailed,
                OF_error,
                (std::string("INTEGER document urn=") + str_doc_urn + " unsupported .mimeType [" + str_doc_mimeType + "]")
                    .c_str());
        }
    }
    else
    {
        return makeOFCondition(
            OFM_somidata, ESomiData_DocumentFailed, OF_error, (std::string("unsupported document urn=") + str_doc_urn).c_str());
    }

    return EC_Normal;
}

OFCondition AutomationContainer::read(const Json::Value& state)
{
    if (!state.isObject())
    {
        return makeOFCondition(OFM_somidata, ESomiData_DocumentFailed, OF_error, ".root object is required");
    }

    folders_.clear();

    const Json::Value& folders = state["folders"];
    if (!folders.isNull())
    {
        if (!folders.isObject())
        {
            return makeOFCondition(OFM_somidata, ESomiData_DocumentFailed, OF_error, ".folders object is required");
        }

        OFCondition cond = EC_Normal;

        for (auto itr = folders.begin(); itr != folders.end(); ++itr)
        {
            std::string name = itr.name();
            if (!itr->isObject())
            {
                return makeOFCondition(OFM_somidata,
                    ESomiData_DocumentFailed,
                    OF_error,
                    (std::string(".folders[\"") + name + "\"] object is required").c_str());
            }

            const Json::Value& documents = (*itr)["documents"];
            if (!documents.isNull())
            {
                if (!documents.isArray())
                {
                    return makeOFCondition(OFM_somidata,
                        ESomiData_DocumentFailed,
                        OF_error,
                        (std::string(".folders[\"") + name + "\"].documents array is required").c_str());
                }

                Json::ArrayIndex k = 0;

                for (; k < documents.size(); k++)
                {
                    DataType data;

                    cond = loadDocument(documents[k], data);

                    if (cond.bad())
                    {
                        return makeOFCondition(OFM_somidata,
                            ESomiData_DocumentFailed,
                            OF_error,
                            (std::string("Failed to load document .folders[\"") + name + "\"]: " + cond.text()).c_str());
                    }

                    auto it = folders_.find(name);
                    if (it == folders_.end())
                    {
                        it = folders_.emplace(name, std::vector<DataType>()).first;
                    }
                    it->second.emplace_back(std::move(data));
                }
            }
        }
    }

    return EC_Normal;
}

struct StoreToJsonVisitor
{
    StoreToJsonVisitor(std::string n) : name(n), cond(EC_Normal)
    {
    }

    void operator()(int i)
    {
        std::string doc_urn(somi::document::URN::Integer);
        doc_urn += name;

        node = Json::objectValue;

        somi::document::JSONObjectStorage json_storage(node);

        somi::document::Meta new_doc_meta(doc_urn, time(0), time(0), "", "text/plain");

        auto doc = std::make_shared<const somi::document::Document>(
            new_doc_meta, std::make_shared<somi::document::Data>(std::to_string(i)));

        cond = json_storage.putDocument(new_doc_meta, doc);
    }

    void operator()(const std::string& s)
    {
        // make a document URN including folder and document names
        std::string doc_urn(somi::document::URN::String);
        doc_urn += name;

        node = Json::objectValue;

        somi::document::JSONObjectStorage json_storage(node);

        somi::document::Meta new_doc_meta(doc_urn, time(0), time(0), "", "text/plain");

        auto doc = std::make_shared<const somi::document::Document>(new_doc_meta, std::make_shared<somi::document::Data>(s));

        cond = json_storage.putDocument(new_doc_meta, doc);
    }

    void operator()(const Json::Value& json)
    {
        // make a document URN including folder and document names
        std::string doc_urn(somi::document::URN::JSON);
        doc_urn += name;

        node = Json::objectValue;

        somi::document::JSONObjectStorage json_storage(node);

        somi::document::Meta new_doc_meta(doc_urn, time(0), time(0), "", "application/json");

        auto doc
            = std::make_shared<const somi::document::Document>(new_doc_meta, std::make_shared<somi::document::JsonData>(json));

        cond = json_storage.putDocument(new_doc_meta, doc);
    }

    void operator()(const std::unique_ptr<somi::hl7::Message>& message)
    {
        // make a document URN including folder and document names
        node = Json::objectValue;

        std::string doc_urn(somi::document::URN::HL7Message);
        doc_urn += name;

        somi::document::JSONObjectStorage json_storage(node);

        somi::document::Meta new_doc_meta(doc_urn, time(0), time(0), "", "application/hl7-v2");

        auto doc = std::make_shared<const somi::document::Document>(
            new_doc_meta, std::make_shared<somi::document::Data>(message->toString()));

        cond = json_storage.putDocument(new_doc_meta, doc);

        if (cond.bad())
            return;
    }

    void operator()(const std::unique_ptr<somi::data::object>& dataset)
    {
        if (!dataset)
            return;

        node = Json::objectValue;

        std::string doc_urn(somi::document::URN::DicomPart10);
        doc_urn += name;

        somi::repr::DicomJsonWriter jwriter(*dataset, true, -1, "");

        // this code must be moved to Storage/Document classes !!!
        std::ostringstream str;

        cond = jwriter.write(str);
        if (cond.bad())
            return;

        somi::document::JSONObjectStorage json_storage(node);

        somi::document::Meta new_doc_meta(doc_urn, time(0), time(0), "", "application/dicom+json");

        auto doc
            = std::make_shared<const somi::document::Document>(new_doc_meta, std::make_shared<somi::document::Data>(str.str()));

        cond = json_storage.putDocument(new_doc_meta, doc);

        if (cond.bad())
            return;
    }

    void operator()(const somi::data::object* dataset)
    {
        if (!dataset)
            return;

        node = Json::objectValue;

        std::string doc_urn(somi::document::URN::DicomPart10);
        doc_urn += name;

        somi::repr::DicomJsonWriter jwriter(*dataset, true, -1, "");

        // this code must be moved to Storage/Document classes !!!
        std::ostringstream str;

        cond = jwriter.write(str);
        if (cond.bad())
            return;

        somi::document::JSONObjectStorage json_storage(node);

        somi::document::Meta new_doc_meta(doc_urn, time(0), time(0), "", "application/dicom+json");

        auto doc
            = std::make_shared<const somi::document::Document>(new_doc_meta, std::make_shared<somi::document::Data>(str.str()));

        cond = json_storage.putDocument(new_doc_meta, doc);

        if (cond.bad())
            return;
    }

    void operator()(const somi::hl7::Message* message)
    {
        if (!message)
            return;

        node = Json::objectValue;

        std::string doc_urn(somi::document::URN::HL7Message);
        doc_urn += name;

        somi::document::JSONObjectStorage json_storage(node);

        somi::document::Meta new_doc_meta(doc_urn, time(0), time(0), "", "application/hl7-v2");

        auto doc = std::make_shared<const somi::document::Document>(
            new_doc_meta, std::make_shared<somi::document::Data>(message->toString()));

        cond = json_storage.putDocument(new_doc_meta, doc);

        if (cond.bad())
            return;
    }

    Json::Value node;
    std::string name;
    OFCondition cond;
};

OFCondition AutomationContainer::store(Json::Value& state) const
{
    state = Json::objectValue;
    // state["urn"] = somi::document::URN::AutomationData;

    if (folders_.size())
    {
        Json::Value jsonFolders = Json::objectValue;
        for (const auto& list : folders_)
        {
            if (list.second.empty())
                continue;

            Json::Value jsonFolder = Json::objectValue;
            Json::Value jsonFolderDocs = Json::arrayValue;

            unsigned int doc_index = 0;
            for (const auto& item : list.second)
            {
                StoreToJsonVisitor visitor(std::to_string(doc_index++));
                std::visit(visitor, item);
                if (visitor.cond.bad())
                    return visitor.cond;

                jsonFolderDocs.append(std::move(visitor.node));
            }
            // jsonFolder["urn"] = somi::document::URN::AutomationFolder + list.first;
            jsonFolder["name"] = list.first;
            jsonFolder["documents"] = std::move(jsonFolderDocs);

            jsonFolders[list.first] = std::move(jsonFolder);
        }
        state["folders"] = std::move(jsonFolders);
    }

    return EC_Normal;
}

OFCondition AutomationContainer::store(std::string& state, bool compact) const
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
            state = Json::writeString(builder, json);
        }
    }
    catch (const std::exception& e)
    {
        cond = makeOFCondition(OFM_somidata, ESomiData_StateStoreFailed, OF_error, e.what());
    }

    return cond;
}

std::string AutomationContainer::toString(bool compact) const
{
    std::string s;
    store(s, compact);
    return s;
}

OFCondition AutomationContainer::enumFolder(const std::string& name, const std::function<bool(const DataType&)>& user) const
{
    if (user == nullptr)
        return EC_IllegalParameter;

    auto it = folders_.find(name);
    if (it == folders_.end())
        return EC_SomiDataNoData;

    (void) std::any_of(it->second.cbegin(),
        it->second.cend(),
        [&user](const auto& m)
        {
            return !user(m);
        });

    return EC_Normal;
}

size_t AutomationContainer::size(const std::string& name) const
{
    auto it = folders_.find(name);

    if (it == folders_.end())
        return 0;

    return it->second.size();
}

OFCondition AutomationContainer::get(const std::string& name, ssize_t pos, const std::function<void(DataType&)>& user)
{
    auto it = folders_.find(name);
    if (it == folders_.end() || (pos < 0 && it->second.empty()) || (pos >= 0 && static_cast<size_t>(pos) >= it->second.size()))
        return EC_IllegalParameter;

    if (pos < 0)
    {
        user(it->second.back());
    }
    else
    {
        auto itd = it->second.begin();
        std::advance(itd, static_cast<size_t>(pos));
        user(*itd);
    }

    return EC_Normal;
}

OFCondition AutomationContainer::get(const std::string& name, ssize_t pos, const std::function<void(somi::data::object*)>& user)
{
    auto it = folders_.find(name);
    if (it == folders_.end() || (pos < 0 && it->second.empty()) || (pos >= 0 && static_cast<size_t>(pos) >= it->second.size()))
        return EC_IllegalParameter;

    const std::unique_ptr<somi::data::object>* pval = nullptr;
    if (pos < 0)
    {
        pval = std::get_if<std::unique_ptr<somi::data::object>>(&(it->second.back()));
    }
    else
    {
        auto itd = it->second.begin();
        std::advance(itd, static_cast<size_t>(pos));
        pval = std::get_if<std::unique_ptr<somi::data::object>>(&(*itd));
    }

    if (!pval || !*pval)
        return EC_IllegalCall;

    user(pval->get());

    return EC_Normal;
}

OFCondition AutomationContainer::cget(
    const std::string& name, ssize_t pos, const std::function<void(const somi::data::object*)>& user) const
{
    auto it = folders_.find(name);
    if (it == folders_.end() || (pos < 0 && it->second.empty()) || (pos >= 0 && static_cast<size_t>(pos) >= it->second.size()))
        return EC_IllegalParameter;

    const std::unique_ptr<somi::data::object>* uptr;
    somi::data::object const* const* cptr = nullptr;
    if (pos < 0)
    {
        uptr = std::get_if<std::unique_ptr<somi::data::object>>(&(it->second.back()));
        if (!uptr)
            cptr = std::get_if<const somi::data::object*>(&(it->second.back()));
    }
    else
    {
        auto itd = it->second.begin();
        std::advance(itd, static_cast<size_t>(pos));
        uptr = std::get_if<std::unique_ptr<somi::data::object>>(&(*itd));
        if (!uptr)
            cptr = std::get_if<const somi::data::object*>(&(*itd));
    }

    if (uptr && *uptr)
    {
        user(uptr->get());
        return EC_Normal;
    }

    if (cptr && *cptr)
    {
        user(*cptr);
        return EC_Normal;
    }

    return EC_IllegalCall;
}

OFCondition AutomationContainer::cget(
    const std::string& name, ssize_t pos, const std::function<void(const somi::hl7::Message*)>& user) const
{
    auto it = folders_.find(name);
    if (it == folders_.end() || (pos < 0 && it->second.empty()) || (pos >= 0 && static_cast<size_t>(pos) >= it->second.size()))
        return EC_IllegalParameter;

    const std::unique_ptr<somi::hl7::Message>* uptr;
    somi::hl7::Message const* const* cptr = nullptr;
    if (pos < 0)
    {
        uptr = std::get_if<std::unique_ptr<somi::hl7::Message>>(&(it->second.back()));
        if (!uptr)
            cptr = std::get_if<const somi::hl7::Message*>(&(it->second.back()));
    }
    else
    {
        auto itd = it->second.begin();
        std::advance(itd, static_cast<size_t>(pos));
        uptr = std::get_if<std::unique_ptr<somi::hl7::Message>>(&(*itd));
        if (!uptr)
            cptr = std::get_if<const somi::hl7::Message*>(&(*itd));
    }

    if (uptr && *uptr)
    {
        user(uptr->get());
        return EC_Normal;
    }

    if (cptr && *cptr)
    {
        user(*cptr);
        return EC_Normal;
    }

    return EC_IllegalCall;
}

OFCondition AutomationContainer::getAsString(const std::string& name, ssize_t pos, std::string& result) const
{
    auto it = folders_.find(name);
    if (it == folders_.end() || (pos < 0 && it->second.empty()) || (pos >= 0 && static_cast<size_t>(pos) >= it->second.size()))
        return EC_IllegalParameter;

    const auto& v = (pos < 0) ? it->second.back() : *it->second.begin();

    if (auto pVal1 = std::get_if<int>(&v))
    {
        result = std::to_string(*pVal1);
    }
    else if (auto pVal2 = std::get_if<std::string>(&v))
    {
        result = *pVal2;
    }
    else if (auto pVal3 = std::get_if<Json::Value>(&v))
    {
        try
        {
            Json::StreamWriterBuilder builder;
            builder["emitUTF8"] = true;
            builder["indentation"] = "";
            result = Json::writeString(builder, *pVal3);
        }
        catch (...)
        {
        }
    }
    else if (auto pVal4 = std::get_if<std::unique_ptr<somi::hl7::Message>>(&v))
    {
        if ((*pVal4) != nullptr)
            result = (*pVal4)->toString();
    }
    else if (auto pVal5 = std::get_if<std::unique_ptr<somi::data::object>>(&v))
    {
        if ((*pVal5) != nullptr)
            result = (*pVal5)->toString();
    }
    else if (auto pVal6 = std::get_if<const somi::data::object*>(&v))
    {
        if ((*pVal6) != nullptr)
            result = (*pVal6)->toString();
    }
    else if (auto pVal7 = std::get_if<const somi::hl7::Message*>(&v))
    {
        if ((*pVal7) != nullptr)
            result = (*pVal7)->toString();
    }

    return EC_Normal;
}

OFCondition AutomationContainer::get(const std::string& name, ssize_t pos, const std::function<void(somi::hl7::Message*)>& user)
{
    auto it = folders_.find(name);
    if (it == folders_.end() || (pos < 0 && it->second.empty()) || (pos >= 0 && static_cast<size_t>(pos) >= it->second.size()))
        return EC_IllegalParameter;

    const std::unique_ptr<somi::hl7::Message>* pval = nullptr;
    if (pos < 0)
    {
        pval = std::get_if<std::unique_ptr<somi::hl7::Message>>(&(it->second.back()));
    }
    else
    {
        auto itd = it->second.begin();
        std::advance(itd, static_cast<size_t>(pos));
        pval = std::get_if<std::unique_ptr<somi::hl7::Message>>(&(*itd));
    }

    if (!pval || !*pval)
        return EC_IllegalCall;

    user(pval->get());

    return EC_Normal;
}

struct CloneDocumentVisitor
{
    CloneDocumentVisitor(somi::data::AutomationContainer::DataType& dest) : doc(dest), cond(EC_Normal)
    {
    }

    void operator()(int i)
    {
        doc = i;
    }

    void operator()(const std::string& s)
    {
        doc = s;
    }

    void operator()(const Json::Value& json)
    {
        doc = json;
    }

    void operator()(const std::unique_ptr<somi::hl7::Message>& message)
    {
        if (!message)
        {
            cond = EC_IllegalParameter;
            return;
        }

        doc = std::make_unique<somi::hl7::Message>(*message);
    }

    void operator()(const std::unique_ptr<somi::data::object>& dataset)
    {
        if (!dataset)
        {
            cond = EC_IllegalParameter;
            return;
        }

        doc = std::make_unique<somi::data::object>(*dataset);
    }

    void operator()(const somi::data::object* dataset)
    {
        if (!dataset)
        {
            cond = EC_IllegalParameter;
            return;
        }
        doc = dataset;
    }

    void operator()(const somi::hl7::Message* message)
    {
        if (!message)
        {
            cond = EC_IllegalParameter;
            return;
        }
        doc = message;
    }

    somi::data::AutomationContainer::DataType& doc;
    OFCondition cond;
};

OFCondition AutomationContainer::clone(DataType& doc, const std::string& name, ssize_t pos)
{
    auto it = folders_.find(name);
    if (it == folders_.end() || (pos < 0 && it->second.empty()) || (pos >= 0 && static_cast<size_t>(pos) >= it->second.size()))
        return EC_IllegalParameter;

    if (pos < 0)
    {
        CloneDocumentVisitor visitor(doc);
        std::visit(visitor, it->second.back());
        if (visitor.cond.bad())
            return visitor.cond;
    }
    else
    {
        auto itd = it->second.begin();
        std::advance(itd, static_cast<size_t>(pos));

        CloneDocumentVisitor visitor(doc);
        std::visit(visitor, it->second.back());
        if (visitor.cond.bad())
            return visitor.cond;
    }

    return EC_Normal;
}

OFCondition AutomationContainer::take(DataType& doc, const std::string& name, ssize_t pos)
{
    auto it = folders_.find(name);
    if (it == folders_.end() || (pos < 0 && it->second.empty()) || (pos >= 0 && static_cast<size_t>(pos) >= it->second.size()))
        return EC_ItemNotFound;

    if (pos < 0)
    {
        doc = std::move(it->second.back());
        it->second.pop_back();
    }
    else
    {
        auto itd = it->second.begin();
        std::advance(itd, static_cast<size_t>(pos));
        doc = std::move(*itd);
        it->second.erase(itd);
    }

    return EC_Normal;
}

OFCondition AutomationContainer::take(std::string& str, const std::string& name, ssize_t pos)
{
    DataType doc;

    OFCondition cond = take(doc, name, pos);
    if (cond.bad())
        return cond;

    const std::string* pval = std::get_if<std::string>(&doc);
    if (pval == nullptr)
        return EC_IllegalCall;

    str = std::move(*pval);

    return EC_Normal;
}

OFCondition AutomationContainer::take(int& i, const std::string& name, ssize_t pos)
{
    DataType doc;

    OFCondition cond = take(doc, name, pos);
    if (cond.bad())
        return cond;

    const int* pival = std::get_if<int>(&doc);
    if (pival != nullptr)
    {
        i = *pival;
        return EC_Normal;
    }

    const std::string* psval = std::get_if<std::string>(&doc);
    if (psval == nullptr)
        return EC_IllegalCall;

    try
    {
        i = std::stoi(*psval);
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(
            OFM_somidata, ESomiData_DocumentFailed, OF_error, (std::string("failed to parse INTEGER: ") + e.what()).c_str());
    }

    return EC_Normal;
}

OFCondition AutomationContainer::take(std::unique_ptr<somi::data::object>& mo, const std::string& name, ssize_t pos)
{
    DataType doc;

    OFCondition cond = take(doc, name, pos);
    if (cond.bad())
        return cond;

    std::unique_ptr<somi::data::object>* pval = std::get_if<std::unique_ptr<somi::data::object>>(&doc);
    if (pval == nullptr)
        return EC_IllegalCall;

    mo = std::move(*pval);

    return EC_Normal;
}

OFCondition AutomationContainer::take(std::vector<std::unique_ptr<somi::data::object>>& moa, const std::string& name)
{
    auto it = folders_.find(name);
    if (it == folders_.end())
        return EC_ItemNotFound;

    size_t pos = 0;
    size_t num = it->second.size();

    while (pos < num)
    {
        std::unique_ptr<somi::data::object> mo;
        OFCondition cond = take(mo, name, static_cast<ssize_t>(pos));
        if (cond.good())
        {
            moa.emplace_back(std::move(mo));
            num--;
        }
        else
            pos++;
    }

    return EC_Normal;
}

OFCondition AutomationContainer::take(std::unique_ptr<somi::hl7::Message>& hl7, const std::string& name, ssize_t pos)
{
    DataType doc;

    OFCondition cond = take(doc, name, pos);
    if (cond.bad())
        return cond;

    std::unique_ptr<somi::hl7::Message>* pval = std::get_if<std::unique_ptr<somi::hl7::Message>>(&doc);
    if (pval == nullptr)
        return EC_IllegalCall;

    hl7 = std::move(*pval);

    return EC_Normal;
}

OFCondition AutomationContainer::take(std::vector<std::unique_ptr<somi::hl7::Message>>& hl7s, const std::string& name)
{
    auto it = folders_.find(name);
    if (it == folders_.end())
        return EC_ItemNotFound;

    size_t pos = 0;
    size_t num = it->second.size();

    while (pos < num)
    {
        std::unique_ptr<somi::hl7::Message> hl7;
        OFCondition cond = take(hl7, name, static_cast<ssize_t>(pos));
        if (cond.good())
        {
            hl7s.emplace_back(std::move(hl7));
            num--;
        }
        else
            pos++;
    }

    return EC_Normal;
}

OFCondition AutomationContainer::remove(const std::string& name, ssize_t pos)
{
    auto it = folders_.find(name);
    if (it == folders_.end() || (pos < 0 && it->second.empty()) || (pos >= 0 && static_cast<size_t>(pos) >= it->second.size()))
    {
        return EC_IllegalParameter;
    }

    if (pos < 0)
    {
        it->second.pop_back();
    }
    else
    {
        auto itd = it->second.begin();
        std::advance(itd, static_cast<size_t>(pos));
        it->second.erase(itd);
    }

    return EC_Normal;
}

OFCondition AutomationContainer::remove(const std::string& name)
{
    auto it = folders_.find(name);
    if (it == folders_.end())
    {
        // отсутствие каталога ошибкой не считаем
        return EC_Normal;
    }
    folders_.erase(it);
    return EC_Normal;
}

OFCondition AutomationContainer::insert(DataType&& doc, const std::string& name, ssize_t pos)
{
    auto it = folders_.find(name);
    if (it == folders_.end())
    {
        if (pos > 0)
            return EC_IllegalParameter;
        it = folders_.emplace(name, std::vector<DataType>()).first;
    }
    else if (pos >= 0 && static_cast<size_t>(pos) > it->second.size())
        return EC_IllegalParameter;

    if (pos < 0 || static_cast<size_t>(pos) == it->second.size())
    {
        it->second.emplace_back(std::move(doc));
    }
    else
    {
        auto itd = it->second.begin();
        std::advance(itd, static_cast<size_t>(pos));
        it->second.emplace(itd, std::move(doc));
    }

    return EC_Normal;
}

OFCondition AutomationContainer::insert(std::vector<std::unique_ptr<somi::data::object>>&& moa, const std::string& name)
{
    for (auto&& mo : moa)
    {
        OFCondition cond = insert(std::move(mo), name, -1);
        if (cond.bad())
            return cond;
    }
    moa.clear();
    return EC_Normal;
}

OFCondition AutomationContainer::replace(DataType&& doc, const std::string& name, ssize_t pos)
{
    auto it = folders_.find(name);
    if (it == folders_.end() || (pos < 0 && it->second.empty()) || (pos >= 0 && static_cast<size_t>(pos) >= it->second.size()))
    {
        return EC_IllegalParameter;
    }

    if (pos < 0)
    {
        it->second.back() = std::move(doc);
    }
    else
    {
        auto itd = it->second.begin();
        std::advance(itd, static_cast<size_t>(pos));
        *itd = std::move(doc);
    }

    return EC_Normal;
}

}
}