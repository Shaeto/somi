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

#ifndef NSSOMI_API_STOW_H
#define NSSOMI_API_STOW_H

#include <somi/logfactory.h>
#include <somi/dataobj.h>
#include <somi/storagebase.h>
#include <somi/webapi/webapi.h>
#include <somi/net/session.h>

class SomiStorageStudy;

namespace somi
{
namespace api
{

class SomiWebSTOWhandler : public somi::web::HTTPRequestHandler, public SomiLogger
{
    typedef struct
    {
        std::string sopUID;
        std::string studyUID;
        std::string seriesUID;
        std::string instanceUID;
        std::string pathData;
        std::string pathImage;
        std::string info;
        std::string retreiveURL;
        bool isOK;
        bool isDICOM;
    } stow_item_t;

    enum class ReportFormat
    {
        repXML = 0,
        repJSON
    };

public:
    typedef struct
    {
        ReportFormat otputType;

        // special params
        std::string storageName;
        std::string studyUID;
        std::string seriesUID;
        std::string instanceUID;
    } STOW_Parameters;

    SomiWebSTOWhandler();
    bool waPost(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waPatch(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;

protected:
    const somi::access::Scopes& scopes() const override
    {
        return m_scopes;
    }

    void audit(std::string_view message) const override;

private:
    somi::access::Scopes m_scopes;

    bool getParameters(const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, STOW_Parameters& params, bool bEnforceStudy = true);

    int processPOST(somi::net::DicomSession session,
        STOW_Parameters& params,
        somi::web::HTTPResponse& rsp,
        std::vector<std::tuple<somi::web::HTTPRequest::multipart_content_t, somi::list>> vContent,
        std::vector<stow_item_t>& vProcessedItems);

    int processPATCH(const STOW_Parameters& params, somi::web::HTTPResponse& rsp);

    bool contentTypeIsSupported(const std::string& sType) const;

    struct _modify_commands
    {
        // list of tag paths for deletion
        std::list<std::string> erase;
        // list of tag paths and values for modification
        std::list<std::pair<std::string, std::string>> modify;
        // list of tag paths and values for insertion
        std::list<std::pair<std::string, std::string>> insert;

        _modify_commands& operator+=(const _modify_commands& rhs)
        {
            erase.insert(erase.end(), rhs.erase.begin(), rhs.erase.end());
            modify.insert(modify.end(), rhs.modify.begin(), rhs.modify.end());
            insert.insert(insert.end(), rhs.insert.begin(), rhs.insert.end());

            return *this;
        }
    };

    int loadCommands(_modify_commands& cmd);
    int patchImages(
        SomiStorageStudy* pStudy, const std::string& studyUID, const std::vector<std::string>& vObjects, _modify_commands& cmd);
    int patchImage(SomiStorageStudy* pStudy, const std::string& studyUID, const std::string& sObjectID, _modify_commands& cmd);
    int patchSeries(SomiStorageStudy* pStudy, const std::string& studyUID, const std::string& seriesUID, _modify_commands& cmd);
    int patchObject(SomiStorageStudy* pStudy,
        const std::string& studyUID,
        const std::string& seriesUID,
        const std::string& instanceUID,
        _modify_commands& cmd);

    bool handleDICOM(
        somi::net::DicomSession session, stow_item_t& item, std::unique_ptr<somi::data::object> dataset, SomiStorage& storage, const somi::list& params);
    bool handleZIP(stow_item_t& item, std::vector<stow_item_t>& vItems, const std::string& studyUID);
    bool handleXML(const stow_item_t& item, const SomiStorage& storage, const somi::list& params);
    bool handleJSON(const stow_item_t& item, const SomiStorage& storage, const somi::list& params);

    bool checkStudyUID(stow_item_t& item, const std::string& studyUID);
    bool checkStudyUID(DcmFileFormat& dff, stow_item_t& item, const std::string& studyUID);

    bool parseAccepted(const std::string& accepted, STOW_Parameters& params);
    void prepareResponseXML(std::string& sReport, const std::vector<stow_item_t>& vItems, const std::string& studyURL);
    void prepareResponseJSON(Json::Value& jReply, const std::vector<stow_item_t>& vItems, const std::string& studyURL);

    Json::Value jPatch;
    Json::Value jPatchResult;
    std::string sErrorMessage;
    std::string sBaseURL;
};

#ifndef DEFAULT_STORAGE_NAME
#define DEFAULT_STORAGE_NAME "default"
#endif

}
}
#endif