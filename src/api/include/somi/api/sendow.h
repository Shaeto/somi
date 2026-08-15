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

#ifndef NSSOMI_API_SENDOW_H
#define NSSOMI_API_SENDOW_H

#include <string>
#include <vector>

#include <somi/logfactory.h>
#include <somi/webapi/webapi.h>
#include <somi/remoteaes.h>
#include <somi/dicom/scu.h>

namespace somi
{
namespace api
{

class SomiWebSendowHandler : public somi::web::HTTPRequestHandler, public SomiLogger
{
public:
    SomiWebSendowHandler() : m_scopes(somi::access::SCOPE_STUDY)
    {
    }

private:
    struct deWebSendowParams
    {
        std::string cmd;

        std::string storage_name;

        std::string local_ae;

        std::string remote_uid;

        somi::net::Address remote_address;

        std::string study_uid;
        bool secured = false;
        int priority = 0;
        unsigned int timeout = 60;
    };

    OFCondition createAndOpenSCU(const deWebSendowParams& params, std::unique_ptr<somi::dicom::scu>& scu);

    OFCondition checkSOP(const deWebSendowParams& params,
        const std::string& sopClassUID,
        Json::Value& jsonSOP,
        Json::Value* jsonParams = nullptr);

    bool getCEcho(const deWebSendowParams& params, somi::web::HTTPResponse& rsp);
    bool getCheckSCU(const deWebSendowParams& params, somi::web::HTTPResponse& rsp);

    bool parseParameters(const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, deWebSendowParams& params);

    bool reportError(somi::web::HTTPResponse& rsp,
        int status_code,
        const std::string& text,
        int err_code = 0,
        std::string detail = "") override;

    bool waPost(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waGet(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;

protected:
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
#endif  // NSSOMI_API_SENDOW_H