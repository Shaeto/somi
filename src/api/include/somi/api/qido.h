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

#ifndef NSSOMI_API_QIDO_H
#define NSSOMI_API_QIDO_H

#include <somi/logfactory.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <somi/webapi/webapi.h>
#include <vector>

namespace somi
{
namespace api
{

class SomiWebQIDOhandler : public somi::web::HTTPRequestHandler, public SomiLogger
{
public:
    enum QueryLevel
    {
        study_level,
        series_level,
        instance_level
    };

public:
    SomiWebQIDOhandler();

    ~SomiWebQIDOhandler() override;

    bool waGet(
        const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;

protected:
    bool makeDataset(const somi::web::HTTPRequest& req, DcmDataset& dset);

    // move this to WadoRS class ?
    static std::string getStudyRetrieveURL(const somi::web::HTTPRequest& req, std::string storage_name, std::string study_uid);
    static std::string getSeriesRetrieveURL(
        const somi::web::HTTPRequest& req, std::string storage_name, std::string study_uid, std::string series_uid);
    static std::string getInstanceRetrieveURL(const somi::web::HTTPRequest& req,
        std::string storage_name,
        std::string study_uid,
        std::string series_uid,
        std::string inst_uid,
        int frame_num = -1);
    static std::string getBulkRetrieveURL(const somi::web::HTTPRequest& req,
        std::string storage_name,
        std::string study_uid,
        std::string series_uid,
        std::string inst_uid,
        int frame_num = -1);

    const somi::access::Scopes& scopes() const override
    {
        return m_scopes;
    }

    void audit(std::string_view message) const override;

private:
    somi::access::Scopes m_scopes;

    bool reportError(somi::web::HTTPResponse& rsp,
        int status_code,
        const std::string& text,
        int err_code = 0,
        std::string detail = "") override;
};

#ifndef DEFAULT_STORAGE_NAME
#define DEFAULT_STORAGE_NAME "default"
#endif
}
}
#endif
