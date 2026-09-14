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

#ifndef NSSOMI_API_WELLKNOWN_H
#define NSSOMI_API_WELLKNOWN_H

#include <somi/webapi/webapi.h>
#include <somi/auth/access.h>
#include <string_view>

namespace somi
{
namespace api
{

class WellknownHandler : public somi::web::HTTPRequestHandler
{
public:
    enum class Type : int
    {
        openidconfiguration = 0
    };

public:
    WellknownHandler() : m_scopes(somi::access::SCOPE_ANY)
    {
    }

private:
    bool waGet(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;

    const somi::access::Scopes& scopes() const override
    {
        return m_scopes;
    }

    void audit(std::string_view message) const override;

private:
    somi::access::Scopes m_scopes;
};

}
}
#endif  // NSSOMI_API_WELLKNOWN_H