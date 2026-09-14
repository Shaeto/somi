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