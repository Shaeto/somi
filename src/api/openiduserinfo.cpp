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

#include <somi/globals.h>
#include <somi/authman.h>
#include <somi/api/openiduserinfo.h>
#include <somi/auth/access.h>
#include <somi/api/utils.h>
#include <somi/logfactory.h>
#include <somi/webapi/webapi.h>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "json/value.h"

namespace somi
{
namespace props {
class Persistence;
}  // namespace props

namespace api
{

using namespace std::literals;

SomiWebOpenIDUserInfoHandler::SomiWebOpenIDUserInfoHandler(somi::props::Persistence& persistence)
: m_scopes(somi::access::SCOPE_OPENID)
, m_persistence(persistence)
{
}

SomiWebOpenIDUserInfoHandler::~SomiWebOpenIDUserInfoHandler()
{
}

bool SomiWebOpenIDUserInfoHandler::hasAccess(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::access::Permission permission) const
{
    if (!credential.valid())
        return false;

    // первый и обязательный scope в списке этого класса это "openid"
    return credential.hasScope(m_scopes.list().front());
}

void SomiWebOpenIDUserInfoHandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool SomiWebOpenIDUserInfoHandler::reportError(
    somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code, std::string detail)
{
    rsp.add_header("WWW-Authenticate", "Bearer error=\"$text\"", true);

    return rsp.reportError(status_code, text);
}

bool SomiWebOpenIDUserInfoHandler::waGet(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    Json::Value reply = Json::objectValue;

    if (!getAuthorisationManager()->findAccessTokenEntry(credential.get_access_token(),
            [&reply, &credential](const auto& index, const auto& entry)
            {
                reply["sub"] = entry.auth_id;

                if (credential.hasScope(somi::access::SCOPE_PROFILE))
                {
                    reply["name"] = entry.auth_name;
                    if (!entry.auth_locale.empty())
                        reply["locale"] = entry.auth_locale;
                    if (!entry.preferred_username.empty())
                        reply["preferred_username"] = entry.preferred_username;
                    // reply["family_name"] = "";
                    // reply["given_name"] = "";
                }

                if (credential.hasScope(somi::access::SCOPE_EMAIL))
                {
                    if (entry.auth_email.length())
                        reply["email"] = entry.auth_email;
                }
            }))
    {
        return reportError(rsp, 400, "invalid_token");
    }

    rsp.status_code(200);
    return rsp.replyJson(reply);
}

}
}