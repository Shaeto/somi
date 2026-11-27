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
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>
#include <somi/auth/access.h>
#include <somi/dataobj.h>
#include <somi/global_logfactory.h>
#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/storagebase.h>
#include <somi/utils/list.h>
#include <somi/webapi/webapi.h>
#include <somi/webapi/webstream.h>

#ifndef _MSC_VER
#include <unistd.h>
#endif

#include <somi/utils/fsutils.h>
#include <somi/utils/utils.h>
#include <somi/process.h>
#include <somi/globals.h>
#include <somi/api/stow.h>
#include <somi/storages.h>
#include <somi/xmlWrite.h>
#include <somi/utils/zip/libzippp.h>
#include <somi/webapi/webdcmstrm.h>
#include <vector>
#include <memory>
#include <cstdlib>
#include <string>
#include <fstream>
#include <algorithm>
#include <iterator>
#include <exception>
#include <functional>
#include <list>
#include <set>
#include <string_view>
#include <tuple>
#include <utility>

#include "json/value.h"

namespace somi
{
namespace api
{

SomiWebSTOWhandler::SomiWebSTOWhandler()
: SomiLogger(getLogStorageFactory(), SOMI_WEBAPI_LOG)
, m_scopes(somi::access::SCOPE_STUDY)
{
    char hostname[1024] = { 0 };
    gethostname(hostname, 1024);
    const char* baseEndpoint = "/api/storages/";
    sBaseURL = "https://";
    sBaseURL += hostname;
    sBaseURL += baseEndpoint;
}

void SomiWebSTOWhandler::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

// long form
// PATCH{ s } /studies/{study}	entire study
// PATCH{ s } /studies/{study}/series/{series}	entire series
// PATCH{ s } /studies/{study}/series/{series}/instances/instance instance

bool SomiWebSTOWhandler::getParameters(const somi::web::HTTPRequest& req,
    [[maybe_unused]] somi::web::HTTPResponse& rsp,
    STOW_Parameters& params,
    [[maybe_unused]] bool bEnforceStudy)
{
    std::string accepted;
    if (req.header("accept", accepted))
    {
        if (!parseAccepted(accepted, params))
            return false;
    }

    req.param("storage", params.storageName);
    if (params.storageName.empty())
    {
        // optional parameter, use 'default' if not specified
        params.storageName = DEFAULT_STORAGE_NAME;
    }

    params.studyUID = req.param("studyuid");
    params.seriesUID = req.param("seriesuid");
    params.instanceUID = req.param("instanceuid");
    return true;
}

int SomiWebSTOWhandler::patchImage(
    SomiStorageStudy* pStudy, const std::string& studyUID, const std::string& sObjectID, _modify_commands& cmd)
{
    int nDoneCount = 0;

    pStudy->updateObject(sObjectID,
        [this, &cmd, &studyUID, &sObjectID, &nDoneCount](
            [[maybe_unused]] const DcmDataset& dset, SomiStorageObjectUpdater& updater)
        {
            bool bOK = true;

            for (const auto& it : cmd.erase)
            {
                Json::Value jRes;
                jRes["op"] = "erase";
                jRes["path"] = it;
                jRes["UID"] = sObjectID;

                OFCondition cond = updater.eraseDicomTag(it);
                if (cond.good())
                {
                    _somiVLOG_WARN("Object %s:%s is modified: erase(%s)", studyUID.c_str(), sObjectID.c_str(), it.c_str());
                    jRes["result"] = "OK";
                }
                else
                {
                    _somiVLOG_ERR("Failed to modify object %s:%s : erase(%s) [%s]",
                        studyUID.c_str(),
                        sObjectID.c_str(),
                        it.c_str(),
                        cond.text());
                    bOK = false;
                    jRes["result"] = "Error";
                    jRes["Comment"] = cond.text();
                }

                jPatchResult.append(jRes);
            }

            for (const auto& it : cmd.modify)
            {
                Json::Value jRes;
                jRes["op"] = "modify";
                jRes["path"] = it.first;
                jRes["UID"] = sObjectID;

                OFCondition cond = updater.modifyDicomTag(it.first, it.second);
                if (cond.good())
                {
                    _somiVLOG_WARN("Object %s:%s is modified : modify(%s)='%s'",
                        studyUID.c_str(),
                        sObjectID.c_str(),
                        it.first.c_str(),
                        it.second.c_str());
                    jRes["result"] = "OK";
                }
                else
                {
                    _somiVLOG_ERR("Failed to modify object %s:%s : modify(%s)='%s' [%s]",
                        studyUID.c_str(),
                        sObjectID.c_str(),
                        it.first.c_str(),
                        it.second.c_str(),
                        cond.text());
                    bOK = false;
                    jRes["result"] = "Error";
                    jRes["Comment"] = cond.text();
                }

                jPatchResult.append(jRes);
            }

            for (const auto& it : cmd.insert)
            {
                Json::Value jRes;
                jRes["op"] = "insert";
                jRes["path"] = it.first;
                jRes["UID"] = sObjectID;

                OFCondition cond = updater.insertDicomTag(it.first, it.second);
                if (cond.good())
                {
                    _somiVLOG_WARN("Object %s:%s is modified : insert(%s)='%s'",
                        studyUID.c_str(),
                        sObjectID.c_str(),
                        it.first.c_str(),
                        it.second.c_str());
                    jRes["result"] = "OK";
                }
                else
                {
                    _somiVLOG_ERR("Failed to modify object %s:%s : insert(%s)='%s' [%s]",
                        studyUID.c_str(),
                        sObjectID.c_str(),
                        it.first.c_str(),
                        it.second.c_str(),
                        cond.text());
                    bOK = false;
                    jRes["result"] = "Error";
                    jRes["Comment"] = cond.text();
                }

                jPatchResult.append(jRes);
            }

            if (bOK)
            {
                nDoneCount++;
            }
            return false;
        });

    return nDoneCount;
}

int SomiWebSTOWhandler::patchImages(
    SomiStorageStudy* pStudy, const std::string& studyUID, const std::vector<std::string>& vObjects, _modify_commands& cmd)
{
    int nRet = 0;

    for (const auto& it : vObjects)
    {
        if (patchImage(pStudy, studyUID, it, cmd))
        {
            nRet++;
            _somiVLOG_DEBUG("Object %s patched", it.c_str());
        }
        else
        {
            _somiVLOG_ERR("Could not patch object %s", it.c_str());
        }
    }
    return nRet;
}

int SomiWebSTOWhandler::patchSeries(
    SomiStorageStudy* pStudy, const std::string& studyUID, const std::string& seriesUID, _modify_commands& cmd)
{
    int nCount = -1;
    std::vector<somi::storage::ObjectInfo> list;

    if (pStudy->getListOfSeriesImages(seriesUID, list) == true)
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
        nCount = patchImages(pStudy, studyUID, vObjects, cmd);
        _somiVLOG_DEBUG("%d obects patched for SeriesID : %s", nCount, seriesUID.c_str());
    }
    else
    {
        _somiVLOG_ERR("Could not fetch ObjectList for SeriesID : %s", seriesUID.c_str());
    }
    return nCount;
}

int SomiWebSTOWhandler::patchObject(SomiStorageStudy* pStudy,
    const std::string& studyUID,
    const std::string& seriesUID,
    const std::string& instanceUID,
    _modify_commands& cmd)
{
    int nCount = -1;
    std::vector<somi::storage::ObjectInfo> list;

    if (pStudy->getListOfSeriesImages(seriesUID, list) == true)
    {
        // load series objects to the result array
        std::vector<std::string> vObjects;
        auto find_it = std::find_if(list.cbegin(),
            list.cend(),
            [&instanceUID](const auto& oi)
            {
                return instanceUID == oi.uid;
            });
        if (find_it != list.end())
            vObjects.emplace_back(find_it->uid);

        _somiVLOG_DEBUG("%d obects listed for SeriesID : %s", (int) vObjects.size(), seriesUID.c_str());
        nCount = patchImages(pStudy, studyUID, vObjects, cmd);
        _somiVLOG_DEBUG("%d obects patched for SeriesID : %s", nCount, seriesUID.c_str());
    }
    else
    {
        _somiVLOG_ERR("Could not fetch ObjectList for SeriesID : %s", seriesUID.c_str());
    }
    return nCount;
}

// example
//{ "op": "remove", "path" : "(0010,0010)" }
//{ "op": "replace", "path" : "(0010,0010)", "value" : "New^Patient"}
//{ "op": "add", "path" : "(0008,1140)[0](0008,1150)", "value" : "1.2.840"}

int SomiWebSTOWhandler::loadCommands(_modify_commands& cmd)
{
    int nRet = 0;

    if (jPatch.isArray())
    {
        int nCount = jPatch.size();
        for (int i = 0; i < nCount; i++)
        {
            std::string sTagPath;
            std::string sValue;

            if (jPatch[i].isMember("path"))
            {
                sTagPath = jPatch[i]["path"].asString();
            }

#if 0
            std::string sType;
            if (jPatch[i].isMember("type"))
            {
                sType = jPatch[i]["type"].asString();
            }
#endif

            if (jPatch[i].isMember("value"))
            {
                sValue = jPatch[i]["value"].asString();
            }
            else if (jPatch[i].isMember("from"))
            {
                sValue = jPatch[i]["from"].asString();
            }

            if (!sTagPath.empty() && jPatch[i].isMember("op"))
            {
                std::string sOperation = jPatch[i]["op"].asString();

                if (sOperation == "add")
                {
                    cmd.insert.emplace_back(sTagPath.c_str(), sValue.c_str());
                    nRet++;
                }
                else if (sOperation == "remove")
                {
                    cmd.erase.emplace_back(sTagPath.c_str());
                    nRet++;
                }
                else if (sOperation == "replace")
                {
                    cmd.modify.emplace_back(sTagPath.c_str(), sValue.c_str());
                    nRet++;
                }
                else
                {
                    _somiVLOG_WARN("Unsupported operation : %s", sOperation.c_str());
                    sErrorMessage = "Unsupported operation";
                }
            }
        }
    }

    return nRet;
}

int SomiWebSTOWhandler::processPATCH(const STOW_Parameters& params, somi::web::HTTPResponse& rsp)
{
    int result = 0;
    int nCount = 0;  // the number of updated instances
    bool bFound = false;

    auto storage = getStorageManager()->getStorageByName(params.storageName);
    if (!storage)
    {
        _somiVLOG_ERR("Storage %s not Found", params.storageName.c_str());
        sErrorMessage = "Storage not found : ";
        sErrorMessage += params.storageName;
    }
    else
    {
        _modify_commands cmd;
        loadCommands(cmd);

        if (!params.studyUID.empty())  // long interface
        {
            SomiStorageStudy* study = storage->getStudy(params.studyUID, true);
            if (study != nullptr)
            {
                SomiStorageItemLocker study_lock(study, true, true, true);

                if (params.seriesUID.empty())
                {
                    std::set<std::string> list;
                    if (study->getListOfSeries(list))
                    {
                        _somiVLOG_DEBUG("Patch StudyID : %s, %d series", params.studyUID.c_str(), (int) list.size());

                        bFound = true;
                        for (const auto& it : list)
                        {
                            int nDone = patchSeries(study, params.studyUID, it, cmd);
                            if (nDone > 0)
                            {
                                nCount += nDone;
                            }
                        }
                    }
                    else
                    {
                        _somiVLOG_ERR("Could not fetch SeriesList for StudyID : %s", params.studyUID.c_str());
                        sErrorMessage = "Could not fetch SeriesList for StudyID : ";
                        sErrorMessage += params.studyUID;
                    }
                }
                else
                {
                    if (params.instanceUID.empty())
                    {
                        int nDone = patchSeries(study, params.studyUID, params.seriesUID, cmd);
                        if (nDone >= 0)
                        {
                            bFound = true;
                            nCount += nDone;
                        }
                    }
                    else
                    {
                        int nDone = patchObject(study, params.studyUID, params.seriesUID, params.instanceUID, cmd);
                        if (nDone >= 0)
                        {
                            bFound = true;
                            nCount += nDone;
                        }
                    }
                }
            }
            else
            {
                _somiVLOG_ERR("Could not fetch studyRecord for UID : %s", params.studyUID.c_str());
                sErrorMessage = "Could not fetch studyRecord for UID : ";
                sErrorMessage += params.studyUID;
            }
        }
        else if (!params.instanceUID.empty())  // short interface
        {
            _somiVLOG_DEBUG("patching Object : %s", params.instanceUID.c_str());

            std::string sStudy = storage->findObjectStudy(params.instanceUID);
            if (!sStudy.empty())
            {
                SomiStorageStudy* study = storage->getStudy(sStudy, true);
                if (study != nullptr)
                {
                    SomiStorageItemLocker study_lock(study, true, true, true);
                    bFound = true;
                    std::vector<std::string> vObjects;
                    vObjects.emplace_back(params.instanceUID.c_str());
                    nCount = patchImages(study, sStudy, vObjects, cmd);
                    _somiVLOG_DEBUG("%d obects patched for ObjectID : %s", nCount, params.instanceUID.c_str());
                }
                else
                {
                    _somiVLOG_ERR("Could not fetch StudyRecord for StudyID : %s", sStudy.c_str());
                    sErrorMessage = "Could not fetch StudyRecord for UID : ";
                    sErrorMessage += sStudy.c_str();
                }
            }
            else
            {
                _somiVLOG_ERR("Could not find StudyID for objectID : %s", params.instanceUID.c_str());
                sErrorMessage = "Could not find StudyID for objectID : ";
                sErrorMessage += params.instanceUID;
            }
        }
        else if (!params.seriesUID.empty())  // short interface
        {
            _somiVLOG_DEBUG("patching Series : %s", params.seriesUID.c_str());

            std::string sStudy = storage->findSeriesStudy(params.seriesUID);
            if (!sStudy.empty())
            {
                // flush index on unlock, write locked, already locked
                SomiStorageStudy* study = storage->getStudy(sStudy, true);
                if (study != nullptr)
                {
                    SomiStorageItemLocker study_lock(study, true, true, true);
                    bFound = true;
                    nCount = patchSeries(study, sStudy, params.seriesUID, cmd);
                }
                else
                {
                    _somiVLOG_ERR("Could not fetch StudyRecord for StudyID : %s", sStudy.c_str());
                    sErrorMessage = "Could not fetch StudyRecord for UID : ";
                    sErrorMessage += params.studyUID;
                }
            }
            else
            {
                _somiVLOG_ERR("Could not find StudyID for SeriesID : %s", params.seriesUID.c_str());
                sErrorMessage = "Could not find StudyID for SeriesID : ";
                sErrorMessage += params.seriesUID;
            }
        }
        else
        {
            _somiLOG_WARN("Unsupported request");
        }
    }

    if (bFound)
    {
        _somiVLOG_INFO("%d objects patched", nCount);
        if (jPatchResult.empty())  // 200 if no body, 204 if body exists
        {
            rsp.status_code(200);
        }
        else
        {
            rsp.status_code(204);
        }

        try
        {
            std::string sRep = jPatchResult.empty() ? " " : jPatchResult.toStyledString();
            rsp.add_header("Content-Length", std::to_string(sRep.length()));  // we know the length so we will use it
            std::string sContentType = "application/json";
            std::unique_ptr<somi::web::DocumentOutputStream> doc_strm = rsp.begin_document_transfer(sContentType, sContentType);

            if (!doc_strm->begin_document("Document", sContentType))
            {
                _somiLOG_ERR("begin_document FAILED");
                result = -1;
            }
            else
            {
                ssize_t rc = doc_strm->write(reinterpret_cast<const uint8_t*>(sRep.c_str()), sRep.length());
                if (rc > 0)
                {
                    _somiVLOG_DEBUG("%zd bytes done", rc);
                }
                else
                {
                    _somiVLOG_ERR("write_document FAILED : %zd", rc);
                }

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
        if (sErrorMessage.empty())
        {
            rsp.reportNotFound();
        }
        else
        {
            rsp.status_code(400);
            rsp.status_message(sErrorMessage);
        }
        result = -1;
    }

    return result;
}

bool SomiWebSTOWhandler::contentTypeIsSupported(const std::string& sType) const
{
    return (sType == "application/dicom" || sType == "application/dicom+xml" || sType == "application/dicom+json"
        || sType == "image/jpeg" || sType == "image/png" || sType == "application/zip"
        || sType == "application/x-zip-compressed");
}

bool SomiWebSTOWhandler::waPost(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    int64_t tStart = getTimeMilliseconds();
    _somiVLOG_DEBUG("waPost START - %s", req.uri().c_str());

    bool bInvalidData = false;
    bool bRet = true;
    int result = -1;
    std::string sMessage;
    std::string sInstanceUID, sSeriesUID, sStudyUID;

    STOW_Parameters params;

    std::string calling_url = req.protocol() + "://" + req.remote_addr(),
                called_url = req.protocol() + "://" + req.host() + req.uri();

    if (getParameters(req, rsp, params, false))
    {
        std::vector<stow_item_t> vProcessedItems;
        std::vector<std::tuple<somi::web::HTTPRequest::multipart_content_t, somi::list>> vContent;
        try
        {
            std::string sContainer;
            std::string sContent;
            std::shared_ptr<somi::web::DocumentInputStream> docStream = req.begin_document_transfer(sContainer, sContent);

            _somiVLOG_DEBUG(
                "Start document %s of type %s, storage : %s", sContainer.c_str(), sContent.c_str(), params.storageName.c_str());

            // we are awaiting for multipart document
            if (docStream != nullptr)
            {
                int partsDone = 0;

                do
                {
                    std::string sContentName;
                    std::string sContentType;

                    uint64_t tStartPart = getTimeMilliseconds();

                    if (!docStream->begin_document(sContentName, sContentType))
                    {
                        // invalid format or the last part of multi-part message
                        if (partsDone == 0)
                        {
                            _somiLOG_ERR("begin_document FAILED");
                            somiLOG_AUDIT("Store");
                            somiVLOG_AUDIT("HOST: %s, USER: %s, POST Study, Storage id: %s, ERROR: begin_document FAILED",
                                req.host().c_str(),
                                credential.get_auth_name().c_str(),
                                params.storageName.c_str());
                        }
                        else
                        {
                            _somiLOG_DEBUG("last part of multipart document");
                        }
                        break;
                    }
                    else
                    {
                        ++partsDone;
                        _somiVLOG_DEBUG("Start document part %s of type %s", sContentName.c_str(), sContentType.c_str());

                        if (sContentType.find("application/dicom") != std::string::npos)
                        {
                            somi::web::DcmInputStream ms(docStream);
                            auto dataset = std::make_unique<somi::data::object>(new DcmFileFormat(), nullptr, true);

                            OFCondition cond = dataset->getDff()->read(ms, EXS_Unknown);
                            if (cond.good())
                            {
                                stow_item_t item;

                                if (checkStudyUID(*(dataset->getDff()), item, params.studyUID))
                                {
                                    _somiVLOG_DEBUG("Start handling object : %s", item.instanceUID.c_str());

                                    auto storage = getStorageManager()->getStorageByName(params.storageName);
                                    if (!storage)
                                    {
                                        _somiVLOG_ERR("Storage %s not Found", params.storageName.c_str());

                                        somiLOG_AUDIT("Store");
                                        somiVLOG_AUDIT(
                                            "HOST: %s, USER: %s, POST Study, Storage id: %s, ERROR: Storage not found",
                                            req.host().c_str(),
                                            credential.get_auth_name().c_str(),
                                            params.storageName.c_str());

                                        bInvalidData = true;
                                        sMessage = "Invalid or missing storage : ";
                                        sMessage += params.storageName;

                                        break;
                                    }
                                    else
                                    {
                                        somi::list uploaderParams;
                                        const int completeMode = 60;

                                        uploaderParams.Add("complete_mode", completeMode, true);
                                        uploaderParams.Add64("t1", tStartPart, true);
                                        uploaderParams.Add64("t2", getTimeMilliseconds(), true);

                                        item.isDICOM = true;
                                        item.isOK = handleDICOM(
                                            somi::net::DicomSession(
                                                0, somi::net::Address(calling_url), somi::net::Address(called_url)),
                                            item,
                                            std::move(dataset),
                                            *storage,
                                            uploaderParams);
                                        if (item.isOK)
                                        {
                                            item.retreiveURL = sBaseURL;

                                            if (params.storageName.empty())
                                            {
                                                item.retreiveURL += "default";
                                            }
                                            else
                                            {
                                                item.retreiveURL += params.storageName;
                                            }

                                            item.retreiveURL += "/rs/studies/";
                                            item.retreiveURL += item.studyUID;
                                            item.retreiveURL += "/series/";
                                            item.retreiveURL += item.seriesUID;
                                            item.retreiveURL += "/instances/";
                                            item.retreiveURL += item.instanceUID;
                                        }
                                        sInstanceUID = item.instanceUID;
                                        sSeriesUID = item.seriesUID;
                                        sStudyUID = item.studyUID;
                                        vProcessedItems.push_back(item);
                                    }
                                }
                                else
                                {
                                    _somiVLOG_WARN("Ignore object with studyUID = %s, expected studyUID = %s",
                                        item.studyUID.c_str(),
                                        params.studyUID.c_str())
                                }
                            }
                            else
                            {
                                _somiVLOG_ERR("Invalid DICOM object : %s", cond.text());

                                somiLOG_AUDIT("Store");
                                somiVLOG_AUDIT(
                                    "HOST: %s, USER: %s, POST Study, Storage id: %s, ERROR: invalid DICOM object: %s",
                                    req.host().c_str(),
                                    credential.get_auth_name().c_str(),
                                    params.storageName.c_str(),
                                    cond.text());

                                bInvalidData = true;
                                sMessage = cond.text();
                                break;
                            }
                        }
                        else  // will do some post-processing
                        {
                            if (contentTypeIsSupported(sContentType))
                            {
                                somi::web::HTTPRequest::multipart_content_t item;
                                item.data = nullptr;
                                item.path = somi::fsutil::getTempFileName(getWorkPath());
                                item.size = 0;
                                item.type = sContentType;

                                FILE* dFl = fopen(item.path.c_str(), "wb");
                                if (dFl != nullptr)
                                {
                                    ssize_t done = 0;
                                    const int dbLen = 4096;
                                    uint8_t dataBuffer[dbLen];

                                    do
                                    {
                                        done = docStream->read(&dataBuffer[0], dbLen);
                                        if (done > 0)
                                        {
                                            if (fwrite(dataBuffer, 1, done, dFl) != size_t(done))
                                            {
                                                _somiVLOG_ERR("Couldn't write file %s", item.path.c_str());

                                                somiLOG_AUDIT("Store");
                                                somiVLOG_AUDIT(
                                                    "HOST: %s, USER: %s, POST Study, Storage id: %s, ERROR: could not write file %s",
                                                    req.host().c_str(),
                                                    credential.get_auth_name().c_str(),
                                                    params.storageName.c_str(),
                                                    item.path.c_str());

                                                break;
                                            }
                                            else
                                            {
                                                item.size += done;
                                            }
                                        }
                                    } while (done > 0);
                                    fclose(dFl);

                                    somi::list uploaderParams;
                                    const int completeMode = 60;

                                    uploaderParams.Add("src_ae", "somi.uploader", true);
                                    uploaderParams.Add("src_host", "127.0.0.1", true);
                                    uploaderParams.Add("dst_ae", "upload.processor", true);
                                    uploaderParams.Add("dst_addr", "", true);
                                    uploaderParams.Add("dst_port", "0", true);
                                    uploaderParams.Add("complete_mode", completeMode, true);
                                    uploaderParams.Add64("t1", tStartPart, true);
                                    uploaderParams.Add64("t2", getTimeMilliseconds(), true);

                                    vContent.emplace_back(item, uploaderParams);
                                    _somiVLOG_DEBUG("Temporary object saved : %s", item.path.c_str());
                                }
                                else
                                {
                                    _somiVLOG_ERR("Couldn't create file %s for writing data of type %s",
                                        item.path.c_str(),
                                        sContentType.c_str());

                                    somiLOG_AUDIT("Store");
                                    somiVLOG_AUDIT(
                                        "HOST: %s, USER: %s, POST Study, Storage id: %s, ERROR: can not create file %s",
                                        req.host().c_str(),
                                        credential.get_auth_name().c_str(),
                                        params.storageName.c_str(),
                                        item.path.c_str());

                                    bInvalidData = true;
                                    sMessage = "Could not store data";
                                    break;
                                }
                            }
                            else
                            {
                                _somiVLOG_ERR("Unsupported content type : %s", sContentType.c_str());

                                somiLOG_AUDIT("Store");
                                somiVLOG_AUDIT(
                                    "HOST: %s, USER: %s, POST Study, Storage id: %s, ERROR: Unsupported content type %s",
                                    req.host().c_str(),
                                    credential.get_auth_name().c_str(),
                                    params.storageName.c_str(),
                                    sContentType.c_str());

                                bInvalidData = true;
                                sMessage = "Unsupported content type - " + sContentType;
                                break;
                            }
                        }
                    }
                } while (1);

                docStream->end_document();
            }
            else
            {
                _somiLOG_ERR("FAILED to create somi::web::DocumentInputStream");
            }
        }
        catch (const std::exception& e)
        {
            _somiVLOG_ERR("Transfer error : %s", e.what());

            somiLOG_AUDIT("Store");
            somiVLOG_AUDIT("HOST: %s, USER: %s, POST Study, Storage id: %s, ERROR: transfer error %s",
                req.host().c_str(),
                credential.get_auth_name().c_str(),
                params.storageName.c_str(),
                e.what());
        }

        if (bInvalidData && vContent.empty())
        {
            rsp.status_code(400);
            if (!rsp.reply(sMessage))
            {
                _somiLOG_ERR("FAILED to reply");
                bRet = false;
            }
        }
        else
        {
            result = processPOST(somi::net::DicomSession(0, somi::net::Address(calling_url), somi::net::Address(called_url)),
                params,
                rsp,
                std::move(vContent),
                vProcessedItems);
        }
    }
    else
    {
        _somiLOG_ERR("getParameters FAILED");
        rsp.status_code(400);
        sMessage = "Invalid data";
        if (!rsp.reply(sMessage))
        {
            _somiLOG_ERR("FAILED to reply");
            bRet = false;
        }
    }

    _somiVLOG_DEBUG("waPost STOP - %d, execution time : %d ms", result, (int) (getTimeMilliseconds() - tStart));

    if (bRet && !bInvalidData)
    {
        somiLOG_AUDIT("Store");
        somiVLOG_AUDIT("Post HOST: %s, USER: %s, POST Study, Storage id: %s, instance UID: %s, study UID: %s, series UID: %s",
            req.host().c_str(),
            credential.get_auth_name().c_str(),
            params.storageName.c_str(),
            sInstanceUID.c_str(),
            sStudyUID.c_str(),
            sSeriesUID.c_str());
    }

    return bRet;
}

bool SomiWebSTOWhandler::waPatch(
    const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    int64_t tStart = getTimeMilliseconds();
    _somiVLOG_DEBUG("waPatch START - %s", req.uri().c_str());

    STOW_Parameters params;
    bool bRet = true;
    int result = -1;

    try
    {
        jPatch = req.json();
    }
    catch (std::exception& e)
    {
        _somiVLOG_ERR("Content ERROR: %s", e.what());
        std::string sMessage = "Failed to parse JSON data";
        rsp.status_code(400);
        if (!rsp.reply(sMessage))
        {
            _somiLOG_ERR("FAILED to reply");
            bRet = false;
        }
        return bRet;
    }

    if (getParameters(req, rsp, params))
    {
        if (jPatch.isNull() || !jPatch.isArray())
        {
            _somiLOG_ERR("JSON object contains NO data");

            rsp.status_code(406);
            std::string sMessage = "Invalid payload data";
            if (!rsp.reply(sMessage))
            {
                _somiLOG_ERR("FAILED to reply");
                bRet = false;
            }
        }
        else
        {
            result = processPATCH(params, rsp);
        }
    }
    else
    {
        _somiLOG_ERR("getParameters FAILED");
    }

    _somiVLOG_DEBUG("waPatch STOP - %d, execution time : %d ms", result, (int) (getTimeMilliseconds() - tStart));

    return bRet;
}

int SomiWebSTOWhandler::processPOST(somi::net::DicomSession session,
    STOW_Parameters& params,
    somi::web::HTTPResponse& rsp,
    std::vector<std::tuple<somi::web::HTTPRequest::multipart_content_t, somi::list>> vContent,
    std::vector<stow_item_t>& vProcessedItems)
{
    int ret = 0;
    bool bWarnings = false;

    if (!vContent.empty())
    {
        auto storage = getStorageManager()->getStorageByName(params.storageName);

        if (!storage)
        {
            _somiVLOG_ERR("Storage %s not Found", params.storageName.c_str());
            sErrorMessage = "Storage not found : ";
            sErrorMessage += params.storageName;
        }
        else
        {
            std::string path;
            while (!vContent.empty())
            {
                auto& it = vContent.back();
                auto& multPart = std::get<0>(it);
                auto& uploaderParams = std::get<1>(it);
                vContent.pop_back();

                time_t tStart = getTimeMilliseconds();
                _somiVLOG_DEBUG("Start processing %s ( %d bytes) of type %s",
                    multPart.path.c_str(),
                    (int) multPart.size,
                    multPart.type.c_str());

                stow_item_t item;
                item.pathData = multPart.path;
                item.isOK = false;
                item.isDICOM = false;

                if (multPart.type == "application/dicom")
                {
                    item.isDICOM = true;

                    item.isOK = handleDICOM(session, item, nullptr, *storage, uploaderParams);
                }
                else if (multPart.type == "application/dicom+xml")  // check next part for "image/..."
                {
                    item.pathImage = std::move(path);
#if 0
                    item.isOK = handleXML(item, *storage, uploaderParams);
#else
                    item.isOK = false;
#endif
                }
                else if (multPart.type == "application/dicom+json")  // check next part for "image/..."
                {
                    item.pathImage = std::move(path);
#if 0
                    item.isOK = handleJSON(item, *storage, uploaderParams);
#else
                    item.isOK = false;
#endif
                }
                else if (multPart.type == "image/jpeg")
                {
                    path = multPart.path;
                    continue;
                }
                else if (multPart.type == "image/png")
                {
                    path = multPart.path;
                    continue;
                }
                else if (multPart.type == "application/zip" || multPart.type == "application/x-zip-compressed")
                {
                    std::vector<stow_item_t> vZIPItems;
                    item.isOK = handleZIP(item, vZIPItems, params.studyUID);
                    if (item.isOK)
                    {
                        for (auto& zit : vZIPItems)
                        {
                            somi::web::HTTPRequest::multipart_content_t newItem;
                            newItem.type = "application/dicom";
                            newItem.path = zit.pathData;
                            newItem.data = nullptr;
                            newItem.size = 0;
                            vContent.push_back({ newItem, uploaderParams });
                        }
                    }
                }
                else
                {
                    item.info = "Invalid content type : ";
                    item.info += multPart.type;
                }

                if (!item.isOK)
                {
                    bWarnings = true;
                }

                _somiVLOG_DEBUG("Processing done in %d ms, result : %s",
                    (int) (getTimeMilliseconds() - tStart),
                    item.isOK ? "OK" : "Error");

                if (item.isDICOM)
                {
                    if (item.isOK)
                    {
                        item.retreiveURL = sBaseURL;

                        if (params.storageName.empty())
                        {
                            item.retreiveURL += "default";
                        }
                        else
                        {
                            item.retreiveURL += params.storageName;
                        }

                        item.retreiveURL += "/rs/studies/";
                        item.retreiveURL += item.studyUID;
                        item.retreiveURL += "/series/";
                        item.retreiveURL += item.seriesUID;
                        item.retreiveURL += "/instances/";
                        item.retreiveURL += item.instanceUID;

                        vProcessedItems.push_back(item);
                    }
                }

                if (multPart.path.length() && somi::fsutil::pathExists(multPart.path))
                {
                    ::unlink(multPart.path.c_str());
                }
            }
        }
    }
    else
    {
        bWarnings = true;
    }

    if (vProcessedItems.empty())
    {
        rsp.status_code(400);
        if (!rsp.reply(sErrorMessage))
        {
            _somiLOG_ERR("FAILED to reply");
        }
        ret = -1;
    }
    else  // some DICOM objects are done
    {
        if (!bWarnings)
        {
            rsp.status_code(200);
        }
        else
        {
            rsp.status_code(202);
        }

        std::string studyURL;
        std::string sReportString;
        std::string sContentType;
        studyURL = sBaseURL;

        if (params.storageName.empty())
        {
            studyURL += "default";
        }
        else
        {
            studyURL += params.storageName;
        }

        studyURL += "/rs/studies/";
        studyURL += vProcessedItems.begin()->studyUID;

        if (params.otputType == ReportFormat::repJSON)
        {
            sContentType = "application/json";
            Json::Value jReply;
            prepareResponseJSON(jReply, vProcessedItems, studyURL);
            sReportString = jReply.toStyledString();
        }
        else
        {
            sContentType = "application/xml";
            prepareResponseXML(sReportString, vProcessedItems, studyURL);
        }

        try
        {
            rsp.add_header("Content-Length", std::to_string(sReportString.length()));  // switch-off chunked mode
            std::unique_ptr<somi::web::DocumentOutputStream> doc_strm = rsp.begin_document_transfer(sContentType, sContentType);

            if (!doc_strm->begin_document(sContentType, sContentType))
            {
                _somiLOG_ERR("begin_document FAILED");
                ret = -1;
            }
            else
            {
                doc_strm->write(reinterpret_cast<const uint8_t*>(sReportString.c_str()), sReportString.length());

                if (!doc_strm->end_document())
                {
                    _somiLOG_ERR("end_document FAILED");
                    ret = -1;
                }
                else
                {
                    if (!doc_strm->finish())
                    {
                        _somiLOG_ERR("finish FAILED");
                        ret = -1;
                    }
                }
            }
        }
        catch (std::exception& e)
        {
            _somiVLOG_ERR("Internal error : %s", e.what());
            rsp.reportInternalError();
            ret = -1;
        }
    }
    return ret;
}

bool SomiWebSTOWhandler::checkStudyUID(DcmFileFormat& dff, stow_item_t& item, const std::string& studyUID)
{
    bool bRet = false;

    DcmDataset* dset = dff.getDataset();
    if (dset == nullptr)
    {
        _somiVLOG_ERR("Can't read image dataset from file '%s'", item.pathData.c_str());
        item.info = "Invalid dataset";
        return bRet;
    }

    const char* _studyUID = nullptr;
    const char* _seriesUID = nullptr;
    const char* _instanceUID = nullptr;
    const char* _sopClassUID = nullptr;

    dset->findAndGetString(DCM_StudyInstanceUID, _studyUID);
    dset->findAndGetString(DCM_SeriesInstanceUID, _seriesUID);
    dset->findAndGetString(DCM_SOPInstanceUID, _instanceUID);
    dset->findAndGetString(DCM_SOPClassUID, _sopClassUID);

    if (_studyUID != nullptr)
    {
        item.studyUID = _studyUID;
        if (studyUID.empty())
        {
            bRet = true;
        }
        else
        {
            std::string sVal = _studyUID;
            bRet = (studyUID == sVal);
            if (!bRet)
            {
                item.info = "Wrong studyID. Will reject this object";  // see 6.6.1.1 of Standard
            }
        }
    }

    if (_seriesUID != nullptr)
    {
        item.seriesUID = _seriesUID;
    }

    if (_instanceUID != nullptr)
    {
        item.instanceUID = _instanceUID;
    }

    if (_sopClassUID != nullptr)
    {
        item.sopUID = _sopClassUID;
    }

    return bRet;
}

bool SomiWebSTOWhandler::checkStudyUID(stow_item_t& item, const std::string& studyUID)
{
    DcmFileFormat dfile;

    OFCondition cond = dfile.loadFile(item.pathData, EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect);
    if (!cond.good())
    {
        _somiVLOG_ERR("Can't open dicom file '%s', %s", item.pathData.c_str(), cond.text());
        item.info = cond.text();
        return false;
    }

    return checkStudyUID(dfile, item, studyUID);
}

bool SomiWebSTOWhandler::handleDICOM(somi::net::DicomSession session,
    stow_item_t& item,
    std::unique_ptr<somi::data::object> dataset,
    SomiStorage& storage,
    const somi::list& params)
{
    bool bRet = false;

    std::string objStudyUID;
    somi::list imgParams = params;
    uint64_t fileSize = 0;

    if (!dataset)
    {
        dataset = std::make_unique<somi::data::object>(new DcmFileFormat(), nullptr, true);
        OFCondition cond = dataset->getDff()->loadFile(item.pathData, EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect);
        if (cond.bad())
        {
            _somiVLOG_ERR("Invalid DICOM file %s: %s", item.pathData.c_str(), cond.text());
            return false;
        }

        if (somi::fsutil::getFileSize(item.pathData, &fileSize))
        {
            imgParams.Add64("s1", fileSize, true);
        }
    }
    else
    {
        E_EncodingType encodingType = EET_ExplicitLength;
        E_TransferSyntax xfer = dataset->getDset()->getOriginalXfer();
        if (xfer == EXS_Unknown)
        {
            // set default
            xfer = EXS_LittleEndianExplicit;
        }
        fileSize = dataset->getDff()->calcElementLength(xfer, encodingType);
        imgParams.Add64("s1", fileSize, true);
    }

    bRet = storage.newObject(session, std::move(dataset), imgParams, nullptr, nullptr, &objStudyUID).good();

    if (getDataProcessor() && objStudyUID.length())
    {
        int completeMode = 60;  // 60 sec TBD REF
        item.studyUID = objStudyUID;
        getDataProcessor()->taskCompleteStudy(storage.getName(), objStudyUID, "", completeMode);
    }
    else
    {
        if (objStudyUID.empty())
        {
            _somiLOG_ERR("Invalid studyUID");
        }
        else
        {
            _somiLOG_ERR("getDataProcessor FAILED");
        }
    }
    return bRet;
}

bool SomiWebSTOWhandler::handleZIP(stow_item_t& item, std::vector<stow_item_t>& vItems, const std::string& studyUID)
{
    bool bRet = false;

    using namespace libzippp;
    ZipArchive zf(item.pathData);

    try
    {
        zf.open(ZipArchive::ReadOnly);
    }
    catch (std::exception& e)
    {
        item.info = "Invalid archive";
        _somiVLOG_ERR("Invalid ZIP archive %s [%s]", item.pathData.c_str(), e.what());
        return bRet;
    }

    std::vector<ZipEntry> entries = zf.getEntries();
    std::vector<ZipEntry>::iterator it;
    for (it = entries.begin(); it != entries.end(); ++it)
    {
        ZipEntry entry = *it;
        // std::string sOriginalName = entry.getName();

        stow_item_t unzippedItem;
        unzippedItem.pathData = somi::fsutil::getTempFileName(getWorkPath());
        std::ofstream ofUnzippedFile(unzippedItem.pathData, std::ios::binary);
        if (ofUnzippedFile.is_open())
        {
            entry.readContent(ofUnzippedFile);
            ofUnzippedFile.close();

            if (checkStudyUID(unzippedItem, studyUID))
            {
                _somiVLOG_DEBUG("Add zipped item %s ( %s : %s)",
                    unzippedItem.pathData.c_str(),
                    unzippedItem.studyUID.c_str(),
                    unzippedItem.instanceUID.c_str());
                vItems.push_back(unzippedItem);
            }
            else
            {
                _somiVLOG_WARN("Item %s is not a valid DICOM file or has wrong studyUID. Will ignore the item.",
                    unzippedItem.pathData.c_str());
            }
        }
        else
        {
            _somiVLOG_ERR("Couldn't open file %s for writing", unzippedItem.pathData.c_str());
        }
    }
    bRet = true;
    zf.close();
    return bRet;
}

// cppcheck-suppress unusedPrivateFunction
bool SomiWebSTOWhandler::handleXML(const stow_item_t& item, const SomiStorage& storage, const somi::list& params)
{
    bool bRet = false;

    (void) item;
    (void) storage;
    (void) params;

    return bRet;
}

// cppcheck-suppress unusedPrivateFunction
bool SomiWebSTOWhandler::handleJSON(const stow_item_t& item, const SomiStorage& storage, const somi::list& params)
{
    bool bRet = false;

    (void) item;
    (void) storage;
    (void) params;

    return bRet;
}

bool SomiWebSTOWhandler::parseAccepted(const std::string& accepted, STOW_Parameters& params)
{
    if (accepted.empty())
    {
        params.otputType = ReportFormat::repJSON;
        return true;
    }

    size_t pos = accepted.find("application/json");
    if (pos != std::string::npos)
    {
        params.otputType = ReportFormat::repJSON;
        return true;
    }

    pos = accepted.find("application/dicom+json");
    if (pos != std::string::npos)
    {
        params.otputType = ReportFormat::repJSON;
        return true;
    }

    pos = accepted.find("application/xml");
    if (pos != std::string::npos)
    {
        params.otputType = ReportFormat::repXML;
        return true;
    }

    pos = accepted.find("application/dicom+xml");
    if (pos != std::string::npos)
    {
        params.otputType = ReportFormat::repXML;
        return true;
    }

    return false;
}

void SomiWebSTOWhandler::prepareResponseJSON(
    Json::Value& jReply, const std::vector<stow_item_t>& vItems, [[maybe_unused]] const std::string& studyURL)
{
    for (const auto& it : vItems)
    {
        Json::Value jItem;

        if (it.isOK)
        {
            jItem["result"] = "OK";
            jItem["URL"] = it.retreiveURL;
            jItem["instanceUID"] = it.instanceUID;
        }
        else
        {
            jItem["result"] = "FAILED";
            jItem["comment"] = it.info;
        }
        jReply.append(jItem);
    }
}

void SomiWebSTOWhandler::prepareResponseXML(
    std::string& sReport, const std::vector<stow_item_t>& vItems, const std::string& studyURL)
{
    XmlNewDocument doc;

    if (!doc)
    {
        _somiLOG_ERR("Can't create XML document");
        return;
    }

    XmlNewNodePtr root = doc.addNode("NativeDicomModel");
    if (!root)
    {
        _somiLOG_ERR("Can't create default root node");
        return;
    }

    root->setAttribute("xmlns", "http://dicom.nema.org/PS3.19/models/NativeDICOM");
    root->setAttribute("xsi:schemaLocation", "http://dicom.nema.org/PS3.19/models/NativeDICOM");
    root->setAttribute("xmlns:xsi", "http://www.w3.org/2001/XMLSchema-instance");

    XmlNewNodePtr pFailed = nullptr;
    XmlNewNodePtr pDone = nullptr;
    int nFailedCount = 1;
    int nProcessedCount = 1;

    for (auto& it : vItems)
    {
        if (it.isOK)
        {
            if (pDone == nullptr)
            {
                pDone = root->addNode("DicomAttribute");
                if (pDone == nullptr)
                {
                    _somiLOG_ERR("Can't create Processed item node");
                    break;
                }
                else
                {
                    pDone->setAttribute("tag", "00081199");
                    pDone->setAttribute("vr", "SQ");
                    pDone->setAttribute("keyword", "ReferencedSOPSequence");
                }
            }

            XmlNewNodePtr pItem = pDone->addNode("Item");
            if (pItem == nullptr)
            {
                _somiLOG_ERR("Can't create Processed item node");
                break;
            }
            else
            {
                pItem->setAttribute("number", std::to_string(nProcessedCount++).c_str());

                XmlNewNodePtr pAttr1 = pItem->addNode("DicomAttribute");
                if (pAttr1 != nullptr)
                {
                    pAttr1->setAttribute("tag", "00081150");
                    pAttr1->setAttribute("vr", "UI");
                    pAttr1->setAttribute("keyword", "ReferencedSOPClassUID");

                    XmlNewNodePtr pValue = pAttr1->addNode("Value");
                    if (pValue != nullptr)
                    {
                        pValue->setAttribute("number", "1");
                        pValue->setString(it.sopUID.c_str());
                    }
                }

                XmlNewNodePtr pAttr2 = pItem->addNode("DicomAttribute");
                if (pAttr2 != nullptr)
                {
                    pAttr2->setAttribute("tag", "00081155");
                    pAttr2->setAttribute("vr", "UI");
                    pAttr2->setAttribute("keyword", "ReferencedSOPInstanceUID");

                    XmlNewNodePtr pValue = pAttr2->addNode("Value");
                    if (pValue != nullptr)
                    {
                        pValue->setAttribute("number", "1");
                        pValue->setString(it.instanceUID.c_str());
                    }
                }

                XmlNewNodePtr pAttr3 = pItem->addNode("DicomAttribute");
                if (pAttr3 != nullptr)
                {
                    pAttr3->setAttribute("tag", "00081190");
                    pAttr3->setAttribute("vr", "UT");
                    pAttr3->setAttribute("keyword", "RetrieveURL");

                    XmlNewNodePtr pValue = pAttr3->addNode("Value");
                    if (pValue != nullptr)
                    {
                        pValue->setAttribute("number", "1");
                        pValue->setString(it.retreiveURL.c_str());
                    }
                }
            }
        }
        else
        {
            if (pFailed == nullptr)
            {
                pFailed = root->addNode("DicomAttribute");
                if (pFailed == nullptr)
                {
                    _somiLOG_ERR("Can't create Failed item node");
                    break;
                }
                else
                {
                    pFailed->setAttribute("tag", "00081198");
                    pFailed->setAttribute("vr", "SQ");
                    pFailed->setAttribute("keyword", "FailedSOPSequence");
                }
            }

            XmlNewNodePtr pItem = pFailed->addNode("Item");
            if (pItem == nullptr)
            {
                _somiLOG_ERR("Can't create Failed item node");
                break;
            }
            else
            {
                pItem->setAttribute("number", std::to_string(nFailedCount++).c_str());

                XmlNewNodePtr pAttr1 = pItem->addNode("DicomAttribute");
                if (pAttr1 != nullptr)
                {
                    pAttr1->setAttribute("tag", "00081150");
                    pAttr1->setAttribute("vr", "UI");
                    pAttr1->setAttribute("keyword", "ReferencedSOPClassUID");

                    XmlNewNodePtr pValue = pAttr1->addNode("Value");
                    if (pValue != nullptr)
                    {
                        pValue->setAttribute("number", "1");
                        pValue->setString(it.sopUID.c_str());
                    }
                }

                XmlNewNodePtr pAttr2 = pItem->addNode("DicomAttribute");
                if (pAttr2 != nullptr)
                {
                    pAttr2->setAttribute("tag", "00081155");
                    pAttr2->setAttribute("vr", "UI");
                    pAttr2->setAttribute("keyword", "ReferencedSOPInstanceUID");

                    XmlNewNodePtr pValue = pAttr2->addNode("Value");
                    if (pValue != nullptr)
                    {
                        pValue->setAttribute("number", "1");
                        pValue->setString(it.instanceUID.c_str());
                    }
                }

                XmlNewNodePtr pAttr3 = pItem->addNode("DicomAttribute");
                if (pAttr3 != nullptr)
                {
                    pAttr3->setAttribute("tag", "00081197");
                    pAttr3->setAttribute("vr", "US");
                    pAttr3->setAttribute("keyword", "FailureReason");

                    XmlNewNodePtr pValue = pAttr3->addNode("Value");
                    if (pValue != nullptr)
                    {
                        pValue->setAttribute("number", "1");
                        pValue->setString("0110");  // processing error
                    }
                }
            }
        }
    }

    XmlNewNodePtr pStudy = root->addNode("DicomAttribute");
    if (pStudy == nullptr)
    {
        _somiLOG_ERR("Can't create Study item node");
    }
    else
    {
        pStudy->setAttribute("tag", "00081190");
        pStudy->setAttribute("vr", "UT");
        pStudy->setAttribute("keyword", "RetrieveURL");

        XmlNewNodePtr pValue = pStudy->addNode("Value");
        if (pValue != nullptr)
        {
            pValue->setAttribute("number", "1");
            pValue->setString(studyURL);  // processing error
        }
    }

    doc.save(sReport);
}

}
}