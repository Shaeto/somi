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

#include <somi/api/jwks.h>

#include "json/value.h"
#include "json/writer.h"

namespace somi
{
namespace api
{

using namespace std::literals;

SomiWebJwksHandler::SomiWebJwksHandler(somi::props::Persistence& persistence)
: m_scopes(somi::access::SCOPE_ANY)
, m_persistence(persistence)
{
}

SomiWebJwksHandler::~SomiWebJwksHandler()
{
}

void SomiWebJwksHandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool SomiWebJwksHandler::reportError(
    somi::web::HTTPResponse& rsp, int status_code, const std::string& text, [[maybe_unused]] int err_code, std::string detail)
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

bool SomiWebJwksHandler::waGet([[maybe_unused]] const somi::access::Credential& credential,
    [[maybe_unused]] const somi::web::HTTPRequest& req,
    somi::web::HTTPResponse& rsp)
{
    Json::Value reply = Json::objectValue;
    reply["keys"] = Json::arrayValue;

    rsp.status_code(200);
    return rsp.replyJson(reply);
}

}
}