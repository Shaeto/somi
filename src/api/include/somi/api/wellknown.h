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