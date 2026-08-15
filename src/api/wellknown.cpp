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

bool WellknownHandler::waGet(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    Json::Value rsp_json;

    if (req.path_id() == int(WellknownHandler::Type::openidconfiguration))
    {
        std::string issuer_url = req.protocol() + "://" + req.host();

        rsp_json["issuer"] = issuer_url;
        rsp_json["token_endpoint"] = issuer_url + "/auth/token";
        rsp_json["revocation_endpoint"] = issuer_url + "/auth/revoke";
        rsp_json["userinfo_endpoint"] = issuer_url + "/auth/userinfo";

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
        rsp_json["grant_types_supported"] = grant_types_supported;

        Json::Value token_endpoint_auth_methods_supported = Json::arrayValue;
        token_endpoint_auth_methods_supported.append("client_secret_post");
        rsp_json["token_endpoint_auth_methods_supported"] = token_endpoint_auth_methods_supported;

        Json::Value response_types_supported = Json::arrayValue;
        response_types_supported.append("token");
        rsp_json["response_types_supported"] = response_types_supported;
    }

    rsp.status_code(200);
    return rsp.replyJson(rsp_json);
}

}
}