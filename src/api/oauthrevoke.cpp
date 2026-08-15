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

#include <somi/api/oauthrevoke.h>
#include <somi/properties/oauthaccessentry.h>
#include <somi/properties/oauthaccesstable.h>
#include <somi/webapi/webapi.h>
#include <somi/globals.h>
#include <somi/authman.h>
#include <somi/api/utils.h>
#include <algorithm>
#include <ctime>
#include <exception>
#include <functional>
#include <utility>
#include <vector>

#include "json/value.h"
#include "json/writer.h"

namespace somi
{
namespace api
{

using namespace std::literals;

SomiWebOAuthRevokeHandler::SomiWebOAuthRevokeHandler(somi::props::Persistence& persistence)
: m_scopes(somi::access::SCOPE_ANY)
, m_persistence(persistence)
{
}

SomiWebOAuthRevokeHandler::~SomiWebOAuthRevokeHandler()
{
}

void SomiWebOAuthRevokeHandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool SomiWebOAuthRevokeHandler::reportError(
    somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code, std::string detail)
{
    Json::Value j;

    j["error"] = text;
    if (detail.size())
    {
        j["error_description"] = detail;
        _somiVLOG_ERR("%d - %s [%s]", status_code, text.c_str(), detail.c_str());
    }
    else
    {
        _somiVLOG_ERR("%d - %s", status_code, text.c_str());
    }

    return rsp.reportErrorJson(status_code, j);
}

bool SomiWebOAuthRevokeHandler::waPost(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    std::string token = req.param("token");
    std::string token_type_hint = req.param("token_type_hint");

    getAuthorisationManager()->auth_revoke_token(token, token_type_hint);

    // всегда отвечаем положительно чтобы не дать возможности подбирать ключи
    Json::Value answer = Json::objectValue;
    rsp.status_code(200);
    return rsp.replyJson(answer);
}

}
}
