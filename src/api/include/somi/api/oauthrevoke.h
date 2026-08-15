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

#ifndef NSSOMI_API_OAUTH_REVOKE_H
#define NSSOMI_API_OAUTH_REVOKE_H

#include <somi/logfactory.h>
#include <somi/webapi/webapi.h>
#include <somi/properties/entities.h>
#include <somi/auth/access.h>
#include <string>
#include <string_view>

namespace somi
{
namespace props
{
class Persistence;
}  // namespace props

namespace api
{

class SomiWebOAuthRevokeHandler : public somi::web::HTTPRequestHandler, public SomiLogger
{
public:
    SomiWebOAuthRevokeHandler(somi::props::Persistence& persistence);

    ~SomiWebOAuthRevokeHandler() override;

    bool waPost(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;

protected:
    const somi::access::Scopes& scopes() const override
    {
        return m_scopes;
    }

    bool reportError(somi::web::HTTPResponse& rsp,
        int status_code,
        const std::string& text,
        int err_code = 0,
        std::string detail = "") override;

    void audit(std::string_view message) const override;

private:
    somi::access::Scopes m_scopes;

    somi::props::Persistence& m_persistence;
};

}
}
#endif