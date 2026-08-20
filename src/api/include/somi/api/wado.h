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

#ifndef NSSOMI_API_WADO_H
#define NSSOMI_API_WADO_H

#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmdata/dcxfer.h>

#include <somi/logfactory.h>
#include <somi/webapi/webapi.h>
#include <somi/storagebase.h>

class DcmFileFormat;

namespace somi
{

namespace repr
{
class Document;
}

namespace api
{

class SomiWebWADOhandler : public somi::web::HTTPRequestHandler, public SomiLogger
{
public:
    enum RetrieveLevel
    {
        // DO NOT MODIFY THESE NUMBERS!!!
        study_level = 10,
        study_metadata_level = 11,
        study_rendered_level = 12,
        study_thumbnail_level = 13,
        study_bulkdata_level = 14,
        study_pixeldata_level = 15,
        series_level = 20,
        series_metadata_level = 21,
        series_rendered_level = 22,
        series_thumbnail_level = 23,
        series_bulkdata_level = 24,
        series_pixeldata_level = 25,
        instance_level = 30,
        instance_metadata_level = 31,
        instance_rendered_level = 32,
        instance_thumbnail_level = 33,
        instance_bulkdata_level = 34,
        instance_pixeldata_level = 35,
        frames_rendered_level = 40,
        frames_thumbnail_level = 41,
        frames_pixeldata_level = 42
    };

    SomiWebWADOhandler();
    ~SomiWebWADOhandler() override;

    bool waGet(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;

protected:
    OFCondition select(
        const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, std::vector<somi::storage::ObjectInfo>& list);

    OFCondition stream(std::string storage_name,
        std::string study_uid,
        const std::vector<somi::storage::ObjectInfo>& list,
        somi::web::HTTPResponse& rsp,
        std::string container_type,
        std::string content_type,
        const std::function<std::pair<OFCondition, std::unique_ptr<somi::repr::Document>>(DcmFileFormat&)>& fDocMaker);

    OFCondition instances(
        const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list);

    OFCondition metadata(
        const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list);

    OFCondition rendered(
        const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list);

    OFCondition thumbnail(
        const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list);

    OFCondition bulkdata(
        const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list);

    OFCondition pixeldata(
        const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, const std::vector<somi::storage::ObjectInfo>& list);

    static std::string getBulkRetrieveURL(const somi::web::HTTPRequest& req,
        std::string storage_name,
        std::string study_uid,
        std::string series_uid,
        std::string inst_uid);

    const somi::access::Scopes& scopes() const override
    {
        return m_scopes;
    }

    void audit(std::string_view message) const override;

private:
    somi::access::Scopes m_scopes;
    E_TransferSyntax m_image_preferred_syntax;
};

}
}
#define WADO_DEF_STORAGENAME "default"

#endif