/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: documents/json_storage.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: implementation of the JSON object node document storage
 *
 */

#include <dcmtk/dcmdata/dcerror.h>
#include <somi/documents/json_storage.h>
#include <somi/documents/json_data.h>
#include <somi/error.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/documents/content_type.h>
#include <somi/documents/data.h>
#include <somi/documents/document.h>
#include <somi/documents/meta.h>
#include <somi/documents/storage.h>
#include <exception>
#include <memory>
#include <string>
#include <vector>

#include "error.h"
#include "json/value.h"

namespace somi
{

namespace document
{

JSONObjectStorage::JSONObjectStorage(Json::Value& json) : m_json(&json), m_readonly(false)
{
}

JSONObjectStorage::JSONObjectStorage(const Json::Value& json) : m_json(const_cast<Json::Value*>(&json)), m_readonly(true)
{
}

OFCondition JSONObjectStorage::getDocumentMeta(Meta& meta)
{
    std::string str_doc_urn;

    try
    {
        const Json::Value& doc_urn = (*m_json)["urn"];
        if (doc_urn.type() != Json::stringValue)
        {
            return makeOFCondition(OFM_somiscript, EDocumentCond_GetMetaFailed, OF_error, ".urn node is empty");
        }

        str_doc_urn = doc_urn.asString();
        if (str_doc_urn.empty())
        {
            return makeOFCondition(OFM_somiscript, EDocumentCond_GetMetaFailed, OF_error, ".urn node is empty");
        }
    }
    catch (const std::exception& be)
    {
        return makeOFCondition(OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, be.what());
    }

    return getDocumentMeta(str_doc_urn, meta);
}

OFCondition JSONObjectStorage::getDocumentMeta(std::string urn, Meta& meta)
{
    try
    {
        const Json::Value& doc_urn = (*m_json)["urn"];
        if (doc_urn.type() != Json::stringValue)
        {
            return makeOFCondition(OFM_somiscript, EDocumentCond_GetMetaFailed, OF_error, ".urn node is empty");
        }

        std::string str_doc_urn = doc_urn.asString();

        if (str_doc_urn != urn)
        {
            return makeOFCondition(
                OFM_somiscript, EDocumentCond_GetMetaFailed, OF_error, (".urn [" + str_doc_urn + "] != [" + urn + "]").c_str());
        }

        const Json::Value& doc_mimeType = (*m_json)["mimeType"];
        if (doc_mimeType.type() != Json::stringValue)
        {
            return makeOFCondition(OFM_somiscript, EDocumentCond_GetMetaFailed, OF_error, ".mimeType node is empty");
        }
        std::string str_doc_mimeType = doc_mimeType.asString();

        const Json::Value& doc_url = (*m_json)["url"];
        if (doc_url.type() != Json::stringValue)
        {
            return makeOFCondition(OFM_somiscript, EDocumentCond_GetMetaFailed, OF_error, ".url node is empty");
        }
        std::string str_doc_url = doc_url.asString();

        int64_t created = 0;
        int64_t updated = created;

        meta = Meta(urn, created, updated, str_doc_url, str_doc_mimeType);
    }
    catch (const std::exception& be)
    {
        return makeOFCondition(OFM_somidocs, EDocumentCond_GetMetaFailed, OF_error, be.what());
    }

    return EC_Normal;
}

OFCondition JSONObjectStorage::getDocument(const Meta& meta, std::shared_ptr<const Document>& document)
{
    if (meta.url().length() && meta.url()[0] == '$')
    {
        try
        {
            // json path, just incomplete demo
            Json::Path path(meta.url());
            Json::Value json_doc = path.resolve(m_json);

            document = std::make_shared<Document>(meta, std::make_shared<JsonData>(json_doc));

            return EC_Normal;
        }
        catch (const std::exception& ex)
        {
        }
    }

    return Storage::getDocument(meta, document);
}

// demo implementation stores as data: encoded (RFC 2397)
OFCondition JSONObjectStorage::putDocument(Meta& meta, std::shared_ptr<const Document>& document)
{
    if (m_readonly)
        return EC_IllegalCall;

    try
    {
        (*m_json)["urn"] = meta.urn();
        (*m_json)["mimeType"] = meta.content_type().mime_type();

        std::string data_url = std::string{ "data:" } + meta.content_type().mime_type() + ",";
        if (document->data())
        {
            data_url += std::string(document->data()->data().begin(), document->data()->data().end());
        }
        (*m_json)["url"] = data_url;
    }
    catch (const std::exception& ex)
    {
        return makeOFCondition(OFM_somidocs, EDocumentCond_PutDocumentFailed, OF_error, ex.what());
    }

    return EC_Normal;
}

}
}