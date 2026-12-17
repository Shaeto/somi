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

#include <somi/api/wellknown.h>
#include <somi/logfactory.h>
#include <somi/webapi/webapi.h>
#include <string>

#include "json/value.h"

namespace somi
{
namespace api
{

void WellknownHandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool WellknownHandler::waGet([[maybe_unused]] const somi::access::Credential& credential,
    const somi::web::HTTPRequest& req,
    somi::web::HTTPResponse& rsp)
{
    Json::Value rsp_json;

    if (req.path_id() == int(WellknownHandler::Type::openidconfiguration))
    {
        std::string issuer_url = req.protocol() + "://" + req.host();

        rsp_json["issuer"] = issuer_url;
        rsp_json["authorization_endpoint"] = issuer_url;
        rsp_json["jwks_uri"] = issuer_url + "/auth/jwks";
        rsp_json["token_endpoint"] = issuer_url + "/auth/token";
        rsp_json["revocation_endpoint"] = issuer_url + "/auth/revoke";
        rsp_json["userinfo_endpoint"] = issuer_url + "/auth/userinfo";
        rsp_json["introspection_endpoint"] = issuer_url + "/auth/introspect";

        /*
                claims_supported = Json::arrayValue;
                claims_supported.append("sub");
                claims_supported.append("email");
                claims_supported.append("name");
                rsp_json["claims_supported"] = claims_supported;
        */

        Json::Value scopes_supported = Json::arrayValue;
        scopes_supported.append("openid");
        scopes_supported.append("profile");
        scopes_supported.append("email");
        rsp_json["scopes_supported"] = scopes_supported;

        Json::Value grant_types_supported = Json::arrayValue;
        grant_types_supported.append("refresh_token");
        grant_types_supported.append("password");
        grant_types_supported.append("client_credentials");
        rsp_json["grant_types_supported"] = grant_types_supported;

        Json::Value token_endpoint_auth_methods_supported = Json::arrayValue;
        token_endpoint_auth_methods_supported.append("client_secret_post");
        token_endpoint_auth_methods_supported.append("client_secret_basic");
        rsp_json["token_endpoint_auth_methods_supported"] = token_endpoint_auth_methods_supported;
        rsp_json["introspection_endpoint_auth_methods_supported"] = token_endpoint_auth_methods_supported;
        rsp_json["revocation_endpoint_auth_methods_supported"] = token_endpoint_auth_methods_supported;

        Json::Value response_types_supported = Json::arrayValue;
        // response_types_supported.append("token");
        rsp_json["response_types_supported"] = response_types_supported;

        Json::Value subject_types_supported = Json::arrayValue;
        subject_types_supported.append("public");
        rsp_json["subject_types_supported"] = subject_types_supported;

        Json::Value id_token_signing_alg_values_supported = Json::arrayValue;
        id_token_signing_alg_values_supported.append("RS256");
        rsp_json["id_token_signing_alg_values_supported"] = id_token_signing_alg_values_supported;
    }

    rsp.status_code(200);
    return rsp.replyJson(rsp_json);
}

}
}