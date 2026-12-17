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

#include <somi/hl7/message.h>
#include <somi/api/utils.h>
#include <somi/utils/utils.h>
#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <sys/types.h>
#include <somi/auth/access.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/storagebase.h>
#include <somi/webapi/webapi.h>
#include <somi/webapi/webstream.h>

BEGIN_EXTERN_C
END_EXTERN_C

#include <somi/globals.h>
#include <somi/storages.h>
#include <somi/net/session.h>
#include <somi/api/hl7.h>
#include <somi/hl7.h>
#include <vector>
#include <memory>
#include <cstdlib>
#include <string>
#include <exception>
#include <regex>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "json/value.h"

namespace somi
{
namespace api
{

SomiWebHL7handler::SomiWebHL7handler() : m_scopes(somi::access::SCOPE_HL7_MESSAGE)
{
}

SomiWebHL7handler::~SomiWebHL7handler()
{
}

void SomiWebHL7handler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool SomiWebHL7handler::reportError(
    somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code, std::string detail)
{
    _somiVLOG_WARN("Scripting API error [%d] [%s] code [%d] detail [%s]", status_code, text.c_str(), err_code, detail.c_str());
    return somi::web::HTTPRequestHandler::reportError(rsp, status_code, text, err_code, detail);
}

bool SomiWebHL7handler::waGet(const somi::access::Credential& credential,
    const somi::web::HTTPRequest& req,
    [[maybe_unused]] somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

#if 0
    try
    {
        // Checking the possibility to accept JSON, except in the case of plain text
        bool can_accept_json = req.accept("application/json", {});
        if (!can_accept_json && req.path_id() != SomiWebHL7handler::raw_message_level)
        {
            reportError(
                rsp, 400, "Please specify header with 'Accept: application/json'. We got this: " + req.header("accept"));
            return false;
        }

        size_t limit, offset;

        std::string str;
        if (!req.param("limit", str) || str.length() == 0)
        {
            // no limit
            limit = 0;
        }
        else
        {
            limit = std::strtoul(str.c_str(), nullptr, 10);
        }

        if (!req.param("offset", str) || str.length() == 0)
        {
            // search from beginning
            offset = 0;
        }
        else
        {
            offset = std::strtoul(str.c_str(), nullptr, 10);
        }

        // Getting the name of the repository
        std::string storageName;
        bool foundStorage = req.param("storage", storageName);

        if (req.param("storage", storageName) || storageName.empty())
        {
            storageName = "default";
        }

        // Getting the storage
        auto storage = getStorageManager()->getStorageByName(storageName);
        if (!storage)
        {
            _somiVLOG_ERR("Storage %s not found", storageName.c_str());
            rsp.status_code(400);
            Json::Value errorResponse;
            errorResponse["error"]["message"] = "Bad request due to storage not found";
            errorResponse["error"]["code"] = 400;
            rsp.replyJson(errorResponse);
            return false;
            ;
        }

        // Request processing depending on path_id
        switch (req.path_id())
        {
            case SomiWebHL7handler::default_level:
            {
                // Returning a list of HL7 messages in JSON format
                // HL7QueryParams params;
                // params.name = storageName;
                //            if (!fillHL7QueryParams(req, params))
                {
                    _somiLOG_ERR("Failed to parse request data");
                    rsp.status_code(400);
                    Json::Value errorResponse;
                    errorResponse["error"]["message"] = "Failed to parse request data";
                    errorResponse["error"]["code"] = 400;
                    rsp.replyJson(errorResponse);
                    return false;
                }

                Json::Value messages(Json::arrayValue);
                int totalCount = 0;
                // if (!storage->getFilteredHL7Data(params, messages, totalCount))
                {
                    _somiLOG_ERR("Failed to get data from DB");
                    rsp.status_code(500);
                    Json::Value errorResponse;
                    errorResponse["error"]["message"] = "Failed to get data from DB";
                    errorResponse["error"]["code"] = 500;
                    rsp.replyJson(errorResponse);
                    return false;
                }

                Json::Value transformedJson;
                transformedJson["limit"] = limit;
                transformedJson["offset"] = offset;
                transformedJson["total"] = totalCount;
                transformedJson["storage"] = storageName;
                transformedJson["messages"] = messages;

                rsp.status_code(200);
                _somiVLOG_DEBUG("waGet STOP, execution time : %d ms", static_cast<int>(getTimeMilliseconds() - tStart));
                return rsp.replyJson(transformedJson);
            }

            case SomiWebHL7handler::raw_message_level:
            case SomiWebHL7handler::metadata_level:
            {
                std::string messageUid;
                {
                    std::string uri = req.uri();

                    // URI like /api/rs/hl7/messages/{messageUID} or /api/rs/hl7/messages/{messageUID}/metadata
                    size_t messages_pos = uri.find("/messages/");
                    if (messages_pos == std::string::npos)
                    {
                        _somiLOG_ERR("URI does not contain '/messages/' segment");
                        rsp.status_code(400);
                        Json::Value errorResponse;
                        errorResponse["error"]["message"] = "Invalid request URI";
                        errorResponse["error"]["code"] = 400;
                        rsp.replyJson(errorResponse);
                        return false;
                    }

                    size_t uid_start = messages_pos + strlen("/messages/");
                    size_t uid_end = uri.find('/', uid_start);

                    if (uid_end == std::string::npos)
                    {
                        uid_end = uri.length();
                    }

                    messageUid = uri.substr(uid_start, uid_end - uid_start);

                    if (messageUid.empty())
                    {
                        _somiLOG_ERR("MessageUID is empty");
                        rsp.status_code(400);
                        Json::Value errorResponse;
                        errorResponse["error"]["message"] = "Bad request due to invalid 'uid' parameter";
                        errorResponse["error"]["code"] = 400;
                        rsp.replyJson(errorResponse);
                        return false;
                    }

                    std::regex uuid_regex("^[a-fA-F0-9]{8}\\-"
                                          "[a-fA-F0-9]{4}\\-"
                                          "[a-fA-F0-9]{4}\\-"
                                          "[a-fA-F0-9]{4}\\-"
                                          "[a-fA-F0-9]{12}$");

                    if (!std::regex_match(messageUid, uuid_regex))
                    {
                        _somiVLOG_ERR("Invalid MessageUID format: %s", messageUid.c_str());
                        rsp.status_code(400);
                        Json::Value errorResponse;
                        errorResponse["error"]["message"] = "Invalid 'uid' parameter format";
                        errorResponse["error"]["code"] = 400;
                        rsp.replyJson(errorResponse);
                        return false;
                    }
                }

                if (req.path_id() == SomiWebHL7handler::raw_message_level)
                {
                    // Return the HL7 message in plain text
                    std::string message;
                    OFCondition cond = storage->loadHL7Message(messageUid, message);
                    if (cond.bad())
                    {
                        _somiLOG_ERR("Failed to open HL7 file");
                        rsp.status_code(404);
                        Json::Value errorResponse;
                        errorResponse["error"]["message"] = (std::string) "HL7 message not found: " + cond.text();
                        errorResponse["error"]["code"] = 404;
                        rsp.replyJson(errorResponse);
                        return false;
                    }

                    rsp.status_code(200);
                    _somiVLOG_DEBUG("waGet STOP, execution time : %d ms", static_cast<int>(getTimeMilliseconds() - tStart));
                    return rsp.reply(message);
                }
                else  // metadata_level
                {
                    Json::Value message;
                    // if (!storage->getHL7MetadataByUid(messageUid, message))
                    {
                        _somiVLOG_ERR("Metadata not found in DB for message UID: %s", messageUid.c_str());
                        Json::Value errorResponse;
                        errorResponse["error"]["message"] = "HL7 message not found";
                        errorResponse["error"]["code"] = 404;
                        rsp.replyJson(errorResponse);
                        return false;
                    }

                    rsp.status_code(200);
                    _somiVLOG_DEBUG("waGet STOP, execution time : %d ms", static_cast<int>(getTimeMilliseconds() - tStart));
                    return rsp.replyJson(message);
                }
            }

            default:
                _somiVLOG_ERR("Invalid path_id: %d", req.path_id());
                rsp.status_code(400);
                Json::Value errorResponse;
                errorResponse["error"]["message"] = "Invalid request";
                errorResponse["error"]["code"] = 400;
                rsp.replyJson(errorResponse);
                return false;
        }
    }
    catch (const std::exception& e)
    {
        _somiVLOG_ERR("Exception caught in waGet: %s", e.what());
        rsp.status_code(500);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Internal Server Error";
        errorResponse["error"]["code"] = 500;
        errorResponse["error"]["details"] = e.what();
        rsp.replyJson(errorResponse);
        return false;
    }
    catch (...)
    {
        _somiLOG_ERR("Unknown exception caught in waGet");
        rsp.status_code(500);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Internal Server Error";
        errorResponse["error"]["code"] = 500;
        rsp.replyJson(errorResponse);
        return false;
    }
#endif

    return true;
}

bool SomiWebHL7handler::waDelete(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    std::string storageName;

    if (!req.param("storage", storageName) || storageName.empty())
    {
        storageName = "default";
    }

    std::string messageUid;

    const auto& paramsMap = req.param();
    auto it = paramsMap.find("messageuid");
    if (it != paramsMap.end())
    {
        messageUid = it->second.front();
    }
    else
    {
        _somiLOG_ERR("Request does't have no message Uid");
        rsp.status_code(400);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Bad request due to missing 'uid' parameter";
        errorResponse["error"]["code"] = 400;
        rsp.replyJson(errorResponse);
        return false;
    }

    std::regex uuid_regex("^[a-fA-F0-9]{8}\\-"
                          "[a-fA-F0-9]{4}\\-"
                          "[a-fA-F0-9]{4}\\-"
                          "[a-fA-F0-9]{4}\\-"
                          "[a-fA-F0-9]{12}$");

    if (!std::regex_match(messageUid, uuid_regex))
    {
        _somiVLOG_ERR("Invalid MessageUID format: %s", messageUid.c_str());
        rsp.status_code(400);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Invalid 'uid' parameter format";
        errorResponse["error"]["code"] = 400;
        rsp.replyJson(errorResponse);
        return false;
    }

    auto storage = getStorageManager()->getStorageByName(storageName);

    if (storage)
    {
        const OFCondition cond = storage->deleteHL7Message(messageUid);
        if (cond.bad())
        {
            _somiVLOG_ERR("Failed to delete HL7 file from disk: %s", messageUid.c_str());
            rsp.status_code(404);
            Json::Value errorResponse;
            errorResponse["error"]["message"] = "HL7 message not found";
            errorResponse["error"]["code"] = 404;
            rsp.replyJson(errorResponse);
            return false;
        }
    }
    else
    {
        rsp.status_code(400);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Bad request due to storage not found";
        errorResponse["error"]["code"] = 400;
        rsp.replyJson(errorResponse);
        return false;
    }

    rsp.status_code(204);
    rsp.reply();

    return true;
}

bool SomiWebHL7handler::waPost(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    std::string storageName;
    if (!req.param("storage", storageName) || storageName.empty())
    {
        storageName = "default";
    }

    std::string hl7Message;

    try
    {
        std::string sContainer;
        std::string sContent;

        std::shared_ptr<somi::web::DocumentInputStream> docStream = req.begin_document_transfer(sContainer, sContent);
        if (docStream == nullptr)
        {
            _somiLOG_ERR("Failed to open document stream");
            rsp.status_code(400);
            Json::Value errorResponse;
            errorResponse["error"]["message"] = "Invalid request. Failed to read HL7 message.";
            errorResponse["error"]["code"] = 400;
            rsp.replyJson(errorResponse);
            return false;
        }

        std::string sContentName;
        std::string sContentType;

        if (docStream->begin_document(sContentName, sContentType))
        {
            ssize_t bytesRead = 0;
            const size_t bufferSize = 4096;
            uint8_t dataBuffer[bufferSize];

            do
            {
                bytesRead = docStream->read(&dataBuffer[0], bufferSize);

                if (bytesRead > 0)
                {
                    hl7Message.append(reinterpret_cast<const char*>(dataBuffer), static_cast<size_t>(bytesRead));
                }
            } while (bytesRead > 0);

            if (!docStream->finish())
            {
                _somiLOG_ERR("Document finish failed");
                rsp.status_code(400);
                Json::Value errorResponse;
                errorResponse["error"]["message"] = "Error finishing HL7 message read.";
                errorResponse["error"]["code"] = 400;
                rsp.replyJson(errorResponse);
                return false;
            }
        }
        else
        {
            _somiLOG_ERR("Begin document failed");
            rsp.status_code(400);
            Json::Value errorResponse;
            errorResponse["error"]["message"] = "Invalid HL7 message format.";
            errorResponse["error"]["code"] = 400;
            rsp.replyJson(errorResponse);
            return false;
        }
    }
    catch (const std::exception& e)
    {
        _somiVLOG_ERR("Exception during document transfer: %s", e.what());
        rsp.status_code(500);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Internal server error.";
        errorResponse["error"]["code"] = 500;
        errorResponse["error"]["details"] = e.what();
        rsp.replyJson(errorResponse);
        return false;
    }

    if (hl7Message.empty())
    {
        _somiLOG_ERR("Error hl7 message is not valid");
        rsp.status_code(400);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Invalid HL7 message.";
        errorResponse["error"]["code"] = 400;
        rsp.replyJson(errorResponse);
        return false;
    }

    auto storage = getStorageManager()->getStorageByName(storageName);
    if (!storage)
    {
        _somiVLOG_ERR("Error, storage %s  not found", storageName.c_str());
        rsp.status_code(400);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Bad request due to storage not found";
        errorResponse["error"]["code"] = 400;
        rsp.replyJson(errorResponse);
        return false;
    }

    const std::string guid = createGUID();

    {
        somi::hl7::Message message;
        if (message.set(hl7Message))
        {
            uint64_t connectionId = 0;

            const std::string protocol = req.protocol();  // like, "hl7" ��� "hl7s"
            const somi::net::Scheme scheme(protocol);

            // Getting a remote address (client's IP address)
            somi::net::Address callingAddress(scheme, somi::net::Host(req.remote_addr()), somi::net::Port(), somi::net::Path());

            // We get the local address (the host requested by the client)
            const somi::net::Host calledHost(req.host());
            somi::net::Address calledAddress(scheme, calledHost, somi::net::Port(), somi::net::Path());

            // Creating a deHL7Session object
            somi::net::HL7Session session(connectionId, callingAddress, calledAddress);
            message.setDefaultCharacterSet(getHL7()->getDefaultCharacterSet(session));

            const OFCondition recordIinsertedDb = storage->addHL7Message(guid, session, message);
            if (recordIinsertedDb.bad())
            {
                _somiLOG_ERR("Error saving hl7");
                rsp.status_code(500);
                Json::Value errorResponse;
                errorResponse["error"]["message"] = "Internal server error while saving HL7 message.";
                errorResponse["error"]["code"] = 500;
                errorResponse["error"]["details"] = "";
                rsp.replyJson(errorResponse);
                return false;
            }
        }
        else
        {
            _somiLOG_ERR("Error parsing hl7 message");
            rsp.status_code(400);
            Json::Value errorResponse;
            errorResponse["error"]["message"] = "Invalid HL7 message format.";
            errorResponse["error"]["code"] = 400;
            rsp.replyJson(errorResponse);
            return false;
        }
    }

    rsp.status_code(201);
    Json::Value successResponse;
    successResponse["uid"] = guid.c_str();
    rsp.replyJson(successResponse);

    return true;
}

bool SomiWebHL7handler::waPut(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    std::string messageUid;

    const auto& paramsMap = req.param();
    auto it = paramsMap.find("messageuid");
    if (it != paramsMap.end())
    {
        messageUid = it->second.front();
    }
    else
    {
        rsp.status_code(400);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Bad request due to missing 'uid' parameter";
        errorResponse["error"]["code"] = 400;
        rsp.replyJson(errorResponse);
        return false;
    }

    std::regex uuid_regex("^[a-fA-F0-9]{8}\\-"
                          "[a-fA-F0-9]{4}\\-"
                          "[a-fA-F0-9]{4}\\-"
                          "[a-fA-F0-9]{4}\\-"
                          "[a-fA-F0-9]{12}$");

    if (!std::regex_match(messageUid, uuid_regex) || messageUid.empty())
    {
        _somiVLOG_ERR("Invalid MessageUID format: %s", messageUid.c_str());
        rsp.status_code(400);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Invalid 'uid' parameter format";
        errorResponse["error"]["code"] = 400;
        rsp.replyJson(errorResponse);
        return false;
    }

    std::string storageName;
    bool foundStorage = req.param("storage", storageName);
    bool foundStorages = req.param("storages", storageName);

    if ((!foundStorage || storageName.empty()) && (!foundStorages || storageName.empty()))
    {
        storageName = "default";
    }

    std::string hl7Message;

    try
    {
        std::string sContainer;
        std::string sContent;

        std::shared_ptr<somi::web::DocumentInputStream> docStream = req.begin_document_transfer(sContainer, sContent);
        if (docStream == nullptr)
        {
            _somiLOG_ERR("Failed to open document stream");
            rsp.status_code(400);
            Json::Value errorResponse;
            errorResponse["error"]["message"] = "Invalid request. Failed to read HL7 message.";
            errorResponse["error"]["code"] = 400;
            rsp.replyJson(errorResponse);
            return false;
        }

        std::string sContentName;
        std::string sContentType;

        if (docStream->begin_document(sContentName, sContentType))
        {
            ssize_t bytesRead = 0;
            const size_t bufferSize = 4096;
            uint8_t dataBuffer[bufferSize];

            do
            {
                bytesRead = docStream->read(&dataBuffer[0], bufferSize);

                if (bytesRead > 0)
                {
                    hl7Message.append(reinterpret_cast<const char*>(dataBuffer), static_cast<size_t>(bytesRead));
                }
            } while (bytesRead > 0);

            if (!docStream->finish())
            {
                _somiLOG_ERR("Document finish failed");
                rsp.status_code(400);

                Json::Value errorResponse;
                errorResponse["error"]["message"] = "Error finishing HL7 message read.";
                errorResponse["error"]["code"] = 400;
                rsp.replyJson(errorResponse);
                return false;
            }
        }
        else
        {
            _somiLOG_ERR("Begin document failed");
            rsp.status_code(400);

            Json::Value errorResponse;
            errorResponse["error"]["message"] = "Invalid HL7 message format.";
            errorResponse["error"]["code"] = 400;
            rsp.replyJson(errorResponse);
            return false;
        }
    }
    catch (const std::exception& e)
    {
        _somiVLOG_ERR("Exception during document transfer: %s", e.what());
        rsp.status_code(500);

        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Internal server error.";
        errorResponse["error"]["code"] = 500;
        errorResponse["error"]["details"] = e.what();
        rsp.replyJson(errorResponse);
        return false;
    }

    if (hl7Message.empty())
    {
        _somiLOG_ERR("HL7 message is empty or invalid");
        rsp.status_code(400);

        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Invalid HL7 message.";
        errorResponse["error"]["code"] = 400;
        rsp.replyJson(errorResponse);
        return false;
    }

    auto storage = getStorageManager()->getStorageByName(storageName);

    if (!storage)
    {
        _somiVLOG_ERR("Error, storage %s  not found", storageName.c_str());
        rsp.status_code(400);

        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Bad request due to storage not found";
        errorResponse["error"]["code"] = 400;
        rsp.replyJson(errorResponse);
        return false;
    }

    somi::hl7::Message message;
    if (message.set(hl7Message))
    {
        const std::string protocol = req.protocol();  // like, "hl7" ��� "hl7s"
        const somi::net::Scheme scheme(protocol);

        // Getting a remote address (client's IP address)
        somi::net::Address callingAddress(scheme, somi::net::Host(req.remote_addr()), somi::net::Port(), somi::net::Path());

        // Get the local address (the host requested by the client)
        const somi::net::Host calledHost(req.host());
        somi::net::Address calledAddress(scheme, calledHost, somi::net::Port(), somi::net::Path());

        // Creating a deHL7Session object
        somi::net::HL7Session session(0, callingAddress, calledAddress);
        message.setDefaultCharacterSet(getHL7()->getDefaultCharacterSet(session));

        OFCondition cond = storage->updateHL7Message(messageUid, message);
        if (cond.bad())
        {
            rsp.status_code(404);
            Json::Value errorResponse;
            errorResponse["error"]["message"] = std::string("Failed to update HL7 message: ") + cond.text();
            errorResponse["error"]["code"] = 404;
            rsp.replyJson(errorResponse);
            return false;
        }
    }
    else
    {
        rsp.status_code(400);
        Json::Value errorResponse;
        errorResponse["error"]["message"] = "Invalid HL7 message format.";
        errorResponse["error"]["code"] = 400;
        rsp.replyJson(errorResponse);
        return false;
    }

    rsp.status_code(200);
    Json::Value successMessage;
    successMessage["message"] = "HL7 message updated successfully.";

    return rsp.replyJson(successMessage);
}

}
}