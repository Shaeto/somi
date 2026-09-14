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

#ifndef NSSOMI_API_DELOW_H
#define NSSOMI_API_DELOW_H

#include <somi/logfactory.h>
#include <somi/webapi/webapi.h>

#include <vector>

class SomiStorageStudy;

namespace somi
{
namespace api
{

class SomiWebDELOWhandler : public somi::web::HTTPRequestHandler, public SomiLogger
{
    typedef struct
    {
        std::string storage;
        std::string patientUID;
        std::string studyUID;
        std::string seriesUID;
        std::string instanceUID;
        int pathID;
    } delow_parameters_t;

public:
    SomiWebDELOWhandler();
    ~SomiWebDELOWhandler() override;

    bool waGet(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waPost(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waHead(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waPut(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waDelete(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waOptions(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waPatch(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;

protected:
    const somi::access::Scopes& scopes() const override
    {
        return m_scopes;
    }

    void audit(std::string_view message) const override;

private:
    somi::access::Scopes m_scopes;

    bool getParameters(const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, delow_parameters_t& params);
    int processDELOW(const delow_parameters_t& params, somi::web::HTTPResponse& rsp);
    int deleteImages(SomiStorageStudy& pStudy, const std::vector<std::string>& vObjects);
    int deleteSeries(SomiStorageStudy& pStudy, const std::string& seriesUID);

    std::vector<std::string> vDeleted;
};

#define DELOW_PATH_LONG 0

#ifndef DEFAULT_STORAGE_NAME
#define DEFAULT_STORAGE_NAME "default"
#endif

}
}
#endif
