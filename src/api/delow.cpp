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

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <stdint.h>
#include <somi/auth/access.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/storagebase.h>
#include <somi/webapi/webapi.h>
#include <somi/webapi/webstream.h>

BEGIN_EXTERN_C
END_EXTERN_C

#include <somi/utils/utils.h>
#include <somi/globals.h>
#include <somi/api/delow.h>
#include <somi/storages.h>
#include <vector>
#include <memory>
#include <string>
#include <algorithm>
#include <iterator>
#include <exception>
#include <string_view>

#include "json/value.h"

namespace somi
{
namespace api
{

SomiWebDELOWhandler::SomiWebDELOWhandler()
: SomiLogger(getLogStorageFactory(), SOMI_WEBAPI_LOG)
, m_scopes(somi::access::SCOPE_STUDY)
{
}

SomiWebDELOWhandler::~SomiWebDELOWhandler()
{
}

void SomiWebDELOWhandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

// short form, may take a long time to proceed
// delete patient NO
// delete patient/UID NO
//$ curl -X DELETE http://localhost:8042/patients/dc65762c-f476e8b9-898834f4-2f8a5014-2599bc94

// delete studies NO
// delete studies/UID YES
//$ curl -X DELETE http://localhost:8042/studies/c4ec7f68-9b162055-2c8c5888-5bf5752f-155ab19f

// delete series NO
// delete series/UID YES
//$ curl -X DELETE http://localhost:8042/series/cceb768f-e0f8df71-511b0277-07e55743-9ef8890d

// delete instances NO
// delete instances/UID YES
//$ curl -X DELETE http://localhost:8042/instances/8e289db9-0e1437e1-3ecf395f-d8aae463-f4bb49fe

// long form
// DELETE{ s } /studies/{study}	delete entire study
// DELETE{ s } /studies/{study}/series/{series}	delete entire series
// DELETE{ s } /studies/{study}/series/{series}/instances/instance delete instance

bool SomiWebDELOWhandler::getParameters(
    const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp, delow_parameters_t& params)
{
    bool bOK = false;

    // use the same as in WADO-URI
    req.param("storage", params.storage);
    if (params.storage.empty())
    {
        // optional parameter, use 'default' if not specified
        params.storage = DEFAULT_STORAGE_NAME;
    }

    if (req.path_id() == DELOW_PATH_LONG)
    {
        params.pathID = DELOW_PATH_LONG;
        params.studyUID = req.param("studyuid");
        params.seriesUID = req.param("seriesuid");
        params.instanceUID = req.param("instanceuid");
        bOK = !params.studyUID.empty();
    }
    else
    {
        _somiLOG_ERR("Invalid parameters");
        rsp.reportError(400, "Method Not Allowed");
        return false;
    }

    if (!bOK)
    {
        _somiLOG_ERR("Invalid parameters");
        rsp.reportError(400, "Method Not Allowed");
    }
    return bOK;
}

int SomiWebDELOWhandler::deleteImages(SomiStorageStudy& pStudy, const std::vector<std::string>& vObjects)
{
    int nRet = 0;

    for (const auto& it : vObjects)
    {
        std::string sVal = it.c_str();
        if (pStudy.removeImage(sVal, nullptr, nullptr) == true)
        {
            vDeleted.emplace_back(sVal);
            nRet++;
            _somiVLOG_DEBUG("Object %s deleted", sVal.c_str());
        }
        else
        {
            _somiVLOG_ERR("Could not delete object %s", sVal.c_str());
        }
        pStudy.flushChanges();
    }
    return nRet;
}

int SomiWebDELOWhandler::deleteSeries(SomiStorageStudy& pStudy, const std::string& seriesUID)
{
    int nCount = -1;
    std::vector<somi::storage::ObjectInfo> list;

    _somiVLOG_DEBUG("Start deleting series : %s", seriesUID.c_str());
    if (pStudy.getListOfSeriesImages(seriesUID, list) == true)
    {
        // load series objects to the result array
        std::vector<std::string> vObjects;
        std::transform(list.cbegin(),
            list.cend(),
            std::back_inserter(vObjects),
            [](const auto& oi)
            {
                return oi.uid;
            });

        _somiVLOG_DEBUG("%d obects listed for SeriesID : %s", (int) vObjects.size(), seriesUID.c_str());
        nCount = deleteImages(pStudy, vObjects);
        _somiVLOG_DEBUG("%d obects deleted for SeriesID : %s", nCount, seriesUID.c_str());
    }
    else
    {
        _somiVLOG_ERR("Could not fetch ObjectList for SeriesID : %s", seriesUID.c_str());
    }
    return nCount;
}

// #define DEBUG_DELETION 1

int SomiWebDELOWhandler::processDELOW(const delow_parameters_t& params, somi::web::HTTPResponse& rsp)
{
    int result = 0;
    int nCount = 0;
    bool bFound = false;
    SomiStorage::deletionStatus eStatus = SomiStorage::delSuccessful;

    auto storage = getStorageManager()->getStorageByName(params.storage);

    if (!storage)
    {
        _somiVLOG_ERR("Storage %s not Found", params.storage.c_str());
    }
    else
    {
        if (params.pathID == DELOW_PATH_LONG)
        {
            _somiVLOG_DEBUG(
                "deleting Object(s) > %s:%s:%s", params.studyUID.c_str(), params.seriesUID.c_str(), params.instanceUID.c_str());

            if (!params.studyUID.empty() && params.seriesUID.empty())  // remove the study
            {
                if (storage->isStudyExists(params.studyUID))
                {
                    _somiVLOG_DEBUG("deleting Study : %s", params.studyUID.c_str());
                    eStatus = storage->tryRemoveStudy(params.studyUID);
                    if (eStatus == SomiStorage::delSuccessful)
                    {
                        nCount = 1;
                        bFound = true;
                    }
                }
                else
                {
                    _somiVLOG_ERR("Unknown study : %s", params.studyUID.c_str());
                }
            }
            else
            {
                SomiStorageStudy* study = storage->getStudy(params.studyUID, true);
                if (study != nullptr)
                {
                    if (!params.seriesUID.empty())
                    {
                        SomiStorageItemLocker study_lock(study, true, true, true);

                        if (params.instanceUID.empty())  // delete series
                        {
                            int nDone = deleteSeries(*study, params.seriesUID);
                            if (nDone >= 0)
                            {
                                bFound = true;
                                nCount += nDone;
                            }
                        }
                        else  // delete objects
                        {
#ifdef DEBUG_DELETION
                            {
                                somi::list list;
                                if (study->getListOfSeriesImages(params.seriesUID, list, true) == true)
                                {
                                    _somiVLOG_DEBUG("SeriesID : %s, %d objects", params.seriesUID.c_str(), list.GetCount());
                                }
                            }
#endif
                            if (study->hasObject(params.instanceUID))
                            {
                                std::vector<std::string> vObjects;
                                vObjects.emplace_back(params.instanceUID.c_str());
                                nCount = deleteImages(*study, vObjects);
                                if (nCount >= 0)
                                {
                                    bFound = true;
                                    //_somiVLOG_DEBUG("deleted ObjectID : %s", params.objectUID.c_str());
                                }
                            }
                            else
                            {
                                _somiVLOG_DEBUG("ObjectID : %s not found", params.instanceUID.c_str());
                            }
#ifdef DEBUG_DELETION
                            {
                                somi::list list;
                                if (study->getListOfSeriesImages(params.seriesUID, list, true) == true)
                                {
                                    _somiVLOG_DEBUG("SeriesID : %s, %d objects", params.seriesUID.c_str(), list.GetCount());
                                }
                            }
#endif
                        }
                    }
                }
                else
                {
                    _somiVLOG_ERR("Could not fetch studyRecord for UID : %s", params.studyUID.c_str());
                }
            }
        }
        else
        {
            _somiLOG_WARN("Unsupported request");
        }
    }

    _somiVLOG_INFO("%d objects deleted", nCount);

    if (bFound)
    {
        rsp.status_code(vDeleted.empty() ? 202 : 200);
        try
        {
            std::string sContentType = "application/json";
            std::unique_ptr<somi::web::DocumentOutputStream> doc_strm = rsp.begin_document_transfer(sContentType, sContentType);

            if (!doc_strm->begin_document("Document", sContentType))
            {
                _somiLOG_ERR("begin_document FAILED");
                result = -1;
            }
            else
            {
                Json::Value jObjs;

                for (auto& it : vDeleted)
                {
                    jObjs.append(it);
                }

                std::string sReport = jObjs.toStyledString();
                doc_strm->write(reinterpret_cast<const uint8_t*>(sReport.c_str()), sReport.length());

                if (!doc_strm->end_document())
                {
                    _somiLOG_ERR("end_document FAILED");
                    result = -1;
                }
                else
                {
                    if (!doc_strm->finish())
                    {
                        _somiLOG_ERR("finish FAILED");
                        result = -1;
                    }
                }
            }
        }
        catch (std::exception& e)
        {
            _somiVLOG_ERR("Internal error : %s", e.what());
            rsp.reportInternalError();
            result = -1;
        }
    }
    else
    {
        if (eStatus == SomiStorage::delBusy)
        {
            // service unavailable
            rsp.reportError(503, "The router is busy");
        }
        else if (eStatus == SomiStorage::delFailed)
        {
            // unprocessable entity
            rsp.reportError(422, "Could not delete");
        }
        else if (eStatus == SomiStorage::delUnknown)
        {
            rsp.reportInternalError();
        }
        else
        {
            rsp.reportNotFound();
        }
        result = -1;
    }

    return result;
}

bool SomiWebDELOWhandler::waGet(const somi::access::Credential& credential,
    [[maybe_unused]] const somi::web::HTTPRequest& req,
    [[maybe_unused]] somi::web::HTTPResponse& rsp)
{
    return false;
}

bool SomiWebDELOWhandler::waPost(const somi::access::Credential& credential,
    [[maybe_unused]] const somi::web::HTTPRequest& req,
    [[maybe_unused]] somi::web::HTTPResponse& rsp)
{
    return false;
}

bool SomiWebDELOWhandler::waHead(const somi::access::Credential& credential,
    [[maybe_unused]] const somi::web::HTTPRequest& req,
    [[maybe_unused]] somi::web::HTTPResponse& rsp)
{
    return false;
}

bool SomiWebDELOWhandler::waPut(const somi::access::Credential& credential,
    [[maybe_unused]] const somi::web::HTTPRequest& req,
    [[maybe_unused]] somi::web::HTTPResponse& rsp)
{
    return false;
}

bool SomiWebDELOWhandler::waDelete(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    int64_t tStart = getTimeMilliseconds();
    _somiVLOG_DEBUG("waDelete START - %s", req.uri().c_str());

    delow_parameters_t params;
    bool bRet = true;
    int result = -1;

    if (getParameters(req, rsp, params))
    {
        result = processDELOW(params, rsp);
    }
    else
    {
        _somiLOG_ERR("getParameters FAILED");
    }

    _somiVLOG_DEBUG("waDelete STOP - %d, execution time : %d ms", result, (int) (getTimeMilliseconds() - tStart));

    return bRet;
}

bool SomiWebDELOWhandler::waOptions(const somi::access::Credential& credential,
    [[maybe_unused]] const somi::web::HTTPRequest& req,
    [[maybe_unused]] somi::web::HTTPResponse& rsp)
{
    return false;
}

bool SomiWebDELOWhandler::waPatch(const somi::access::Credential& credential,
    [[maybe_unused]] const somi::web::HTTPRequest& req,
    [[maybe_unused]] somi::web::HTTPResponse& rsp)
{
    return false;
}

}
}