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

#include <somi/api/scripting.h>
#include <somi/scripting/context.h>
#include <somi/scripting/factory.h>
#include <somi/scripting/library.h>
#include <somi/documents/json_storage.h>
#include <somi/documents/urn.h>
#include <somi/globals.h>
#include <somi/data/sequence.h>
#include <somi/data/keyvalues.h>
#include <somi/machine/library.h>
#include <somi/aes.h>
#include <somi/messenger.h>
#include <somi/localaes.h>
#include <somi/remoteaes.h>
#include <somi/hl7.h>
#include <somi/hl7service.h>
#include <somi/hl7remote.h>
#include <dcmtk/ofstd/ofcond.h>
#include <time.h>
#include <somi/auth/access.h>
#include <somi/data/container.h>
#include <somi/deque.h>
#include <somi/documents/content_type.h>
#include <somi/documents/data.h>
#include <somi/documents/document.h>
#include <somi/documents/meta.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/machine.h>
#include <somi/scripting/interpreter.h>
#include <somi/webapi/webapi.h>
#include <algorithm>
#include <cctype>
#include <exception>
#include <istream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "json/value.h"

namespace somi
{
namespace api
{

SomiWebScriptExecutionHandler::SomiWebScriptExecutionHandler(somi::lua::Factory* lua_factory)
: m_scopes(somi::access::SCOPE_SCRIPTING)
{
    m_lua_factory = lua_factory;
    m_exec_timeout = 10;
}

void SomiWebScriptExecutionHandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool SomiWebScriptExecutionHandler::reportError(
    somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code, std::string detail)
{
    _somiVLOG_ERR("Scripting API error [%d] [%s] code [%d] detail [%s]", status_code, text.c_str(), err_code, detail.c_str());
    return somi::web::HTTPRequestHandler::reportError(rsp, status_code, text, err_code, detail);
}

// HTTP POST - executes lua script in the router environment
// see doc/api/scripting/openapi.yaml
bool SomiWebScriptExecutionHandler::waPost([[maybe_unused]] const somi::access::Credential& credential,
    const somi::web::HTTPRequest& req,
    somi::web::HTTPResponse& rsp)
{
    _somiVLOG_INFO("API SCRIPTING POST - %s", req.uri().c_str());

    Json::Value req_json;

    try
    {
        req_json = req.json();
    }
    catch (const std::exception& /*e*/)
    {
        reportError(rsp, 400, "Failed to parse JSON data");
        return false;
    }

    // load lua code into interpreter

    Json::Value code = req_json["code"];

    if (code.type() != Json::objectValue)
    {
        reportError(rsp, 400, ".code node is empty");
        return false;
    }

    somi::document::JSONObjectStorage code_storage(code);

    somi::document::Meta code_meta;
    OFCondition cond = code_storage.getDocumentMeta(code_meta);

    if (cond.bad())
    {
        reportError(rsp, 400, std::string("Failed to request document from .code: ") + cond.text());
        return false;
    }

    if (!somi::document::URN::matches(somi::document::URN::LuaCode, code_meta.urn()))
    {
        reportError(rsp, 400, std::string("Not supported URN in .code.urn: ") + code_meta.urn());
        return false;
    }

    // script code is located in .code.url encoded as required by RFC 2397

    // additionally check mimeType, just to meet general requirements

    const std::string& str_code_mimeType = code_meta.content_type().mime_type();
    if (str_code_mimeType != "application/x-lua" && str_code_mimeType != "text/x-lua")
    {
        reportError(rsp, 400, ".code.mimeType is invalid (" + str_code_mimeType + ")");
        return false;
    }

    std::unique_ptr<std::istream> strm;

    cond = code_storage.getDocumentStream(code_meta.urn(), strm);
    if (cond.bad())
    {
        reportError(rsp, 400, std::string("CODE document urn=") + code_meta.urn() + ", failed to open: " + cond.text());
        return false;
    }

    if (!m_lua_factory)
    {
        reportError(rsp, 400, "Lua interpreter is not available");
        return false;
    }

    std::unique_ptr<somi::lua::Interpreter> dscr = m_lua_factory->allocate();
    if (!dscr)
    {
        reportError(rsp, 400, "Failed to initialise lua interpreter");
        return false;
    }

    dscr->setExecutionTimeout(static_cast<int>(m_exec_timeout));
    dscr->enableStdout(true);

    // lets try to get a code (optional) name from urn
    auto names = somi::document::URN::parts(somi::document::URN::LuaCode, code_meta.urn());
    std::string lua_code_name;

    if (names.size())
    {
        lua_code_name = names[0];
        lua_code_name.erase(std::remove_if(lua_code_name.begin(),
                                lua_code_name.end(),
                                [](char c)
                                {
                                    return !std::isalnum(c);
                                }),
            lua_code_name.end());
    }

    cond = dscr->loadStream(*strm.get(), lua_code_name);
    if (cond.bad())
    {
        reportError(rsp, 400, std::string("Failed to load script from .code.url: ") + cond.text());
        return false;
    }

    // deDicomSession session;

    somi::lua::Context ls(nullptr,
        somi::lua::getFactory(),
        getLogStorageFactory(),
        somi::data::getKeyValues(),
        somi::data::getSequences(),
        somi::machine::getMachine(),
        getIPCMessenger(),
        getAES()->getLocalAEManager(),
        getAES()->getRemoteAEManager(),
        getHL7()->getHL7ServiceManager(),
        getHL7()->getHL7RemoteManager());

    // load incoming documents into the machine context

    const Json::Value context = req_json["context"];

    if (context.type() != Json::nullValue)
    {
        if (context.type() != Json::objectValue)
        {
            reportError(rsp, 400, ".context node has invalid type");
            return false;
        }

        Json::Value context_documents = context["data"];

        if (context_documents.type() != Json::nullValue)
        {
            try
            {
                cond = ls.data().read(context_documents);

                if (cond.bad())
                {
                    reportError(rsp, 400, std::string("Failed to load document from .context.data: ") + cond.text());
                    return false;
                }
            }
            catch (std::exception& e)
            {
                reportError(rsp, 400, std::string("Failed to load document from .context.data: ") + e.what());
                return false;
            }
        }
    }

    // _somiVLOG_DEBUG("Machine state before: %s", data->toString().c_str());

    cond = dscr->execute(ls);

    // _somiVLOG_DEBUG("Machine state after: %s", data->toString().c_str());

    if (cond.bad())
    {
        reportError(rsp, 400, std::string("Context execution failed: ") + cond.text());
        return false;
    }

    rsp.status_code(201);  // No content code

    Json::Value rsp_json = Json::objectValue;

    rsp_json["urn"] = std::string(somi::document::URN::ScriptExecResponse);

    ls.store(rsp_json["context"]);

    {
        rsp_json["console"] = Json::objectValue;

        somi::document::JSONObjectStorage json_storage(rsp_json["console"]["stdout"]);

        somi::document::Meta new_doc_meta(std::string(somi::document::URN::Stdout) + "lua", time(0), time(0), "", "text/plain");

        auto doc = std::make_shared<const somi::document::Document>(
            new_doc_meta, std::make_shared<somi::document::Data>(dscr->luaStdout().to_string()));

        cond = json_storage.putDocument(new_doc_meta, doc);
    }

    return rsp.replyJson(rsp_json);
}

}
}