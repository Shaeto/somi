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