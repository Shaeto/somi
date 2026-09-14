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

#ifndef NSSOMI_API_SCRIPTING_H
#define NSSOMI_API_SCRIPTING_H

#include <somi/logfactory.h>
#include <somi/webapi/webapi.h>

// the scripting web api
// read doc/api/scripting/openapi.yaml


namespace somi
{

namespace lua
{
class Factory;
}

namespace api
{

class SomiWebScriptExecutionHandler : public somi::web::HTTPRequestHandler, public SomiLogger
{
public:
    SomiWebScriptExecutionHandler(somi::lua::Factory* lua_factory);

private:
    bool reportError(
        somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code = 0, std::string detail = "") override;

    // requests dispatchers
    bool waPost(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;

    const somi::access::Scopes& scopes() const override
    {
        return m_scopes;
    }

    void audit(std::string_view message) const override;

private:
    somi::access::Scopes m_scopes;
    somi::lua::Factory* m_lua_factory;
    unsigned int m_exec_timeout;
};

}
}
#endif
