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
