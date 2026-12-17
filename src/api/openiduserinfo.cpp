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
namespace props
{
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

bool SomiWebOpenIDUserInfoHandler::hasAccess(const somi::access::Credential& credential,
    [[maybe_unused]] const somi::web::HTTPRequest& req,
    [[maybe_unused]] somi::access::Permission permission) const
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

bool SomiWebOpenIDUserInfoHandler::reportError(somi::web::HTTPResponse& rsp,
    int status_code,
    const std::string& text,
    [[maybe_unused]] int err_code,
    [[maybe_unused]] std::string detail)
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
            [&reply, &credential]([[maybe_unused]] const auto& index, const auto& entry)
            {
                reply["sub"] = entry.authUid;
                reply["auth_id"] = credential.get_auth_id();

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