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

#include <somi/dicom/scugcs.h>
#include <somi/crypto/hashes.h>

#include <dcmtk/dcmdata/dcostrmb.h>
#include <dcmtk/dcmdata/dcwcache.h>
#include <dcmtk/dcmdata/dcdeftag.h>

#include <json/reader.h>

#include <filesystem>

namespace somi
{

namespace dicom
{

#define DEF_TIMEOUT_SEC 60
#define DEF_GCS_BUCKET "somibucket"  // in lower case

struct gcs_upload_context_t
{
    DcmFileFormat* dff;
    E_TransferSyntax xfer;
    scugcs* owner;
};

//////////////////////////////////////////////////////////////////////////
/* ---------------- class scugcs ---------------- */
scugcs::scugcs(const SomiLogger& logger, scu_context&& ctx) : scuweb(logger, std::move(ctx))
{
    m_nBytesReceived = 0;
    m_nBytesSent = 0;
}

scugcs::~scugcs(void)
{
    scugcs::close();
}

void scugcs::close()
{
}

OFCondition scugcs::openGCSSCU(std::unique_ptr<somi::net::Connection> conn,
    const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,
    std::optional<unsigned int> idx_local_device,
    std::optional<unsigned int> idx_remote_device)
{
    OFCondition cond = scu::open(std::move(conn), callingAddress, calledAddress, idx_local_device, idx_remote_device);
    if (cond.bad())
        return cond;

    startTimers();

    // get bucket name
    m_Bucket = DEF_GCS_BUCKET;

    if (!m_calledAddress.host().toString().empty())  // example: GCS://a-galilov:443/
    {
        m_Bucket = m_calledAddress.host().toString();
    }
    else
    {
        _somiVLOG_WARN("default bucket name used : %s", m_Bucket.c_str());
    }

    if (!getAccessCredentials(m_calledAddress))
    {
        _somiVLOG_ERR("scugcs::getAccessCredentials FAILED for %s", m_calledAddress.toString().c_str());
        return EC_IllegalParameter;
    }
    else
    {
        _somiVLOG_DEBUG(
            "scugcs::open credentials : project=%s, token length=%d bytes", m_ProjectID.c_str(), (int) m_accessToken.length());
        return EC_Normal;
    }
}

// TBD ref
void progressCallback(void* callbackData, T_DIMSE_StoreProgress* progress, T_DIMSE_C_StoreRQ* /*req*/);


//////////////////////////////////////////////////////////////////////////
// callbacks

static size_t CurlWrite_CallbackFunc_StdString(void* contents, size_t size, size_t nmemb, std::string* stg)
{
    if (contents == nullptr)
    {
        somiLOG_ERR("callback invalid param - contents");
        return 0;
    }

    if (stg == nullptr)
    {
        somiLOG_ERR("callback invalid param - stg");
        return 0;
    }
    ((std::string*) stg)->append(reinterpret_cast<char*>(contents), size * nmemb);
    return (size * nmemb);
}

//////////////////////////////////////////////////////////////////////////

size_t scugcs::curlReadCallbackFunc(void* dest, size_t size, size_t nmemb, void* userp)
{
    gcs_upload_context_t* pCtx = static_cast<gcs_upload_context_t*>(userp);
    const size_t nBufferSize = size * nmemb;
    size_t nBytesDone = 0;
    DcmOutputBufferStream outBuf(dest, nBufferSize);
    DcmWriteCache wcache;
    auto cond = pCtx->dff->write(
        outBuf, pCtx->xfer, EET_ExplicitLength, &wcache, EGL_recalcGL, EPD_noChange, 0, 0, 0, EWM_updateMeta);
    if (cond == EC_Normal || cond == EC_StreamNotifyClient)
    {
        void* readBuf = nullptr;
        offile_off_t length;
        outBuf.flushBuffer(readBuf, length);
        nBytesDone = static_cast<size_t>(length);
        _somiVLOG_DEBUG("The body has been sent, %zu bytes", nBytesDone);
    }
    else
    {
        _somiVLOG_ERR("Write to stream FAILED : %s", cond.text());
        nBytesDone = 0;
    }
    return nBytesDone;  // no more data left to deliver
}

bool scugcs::checkResponse(const std::string& sResponse)
{
    bool bRet = false;

    Json::CharReaderBuilder rbuilder;
    std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
    Json::Value info;
    std::string errorbuffer;

    if (reader->parse(sResponse.c_str(), sResponse.c_str() + sResponse.length(), &info, &errorbuffer))
    {
        if (info.isMember("error"))
        {
            _somiVLOG_ERR("FAILED : code %s, message %s",
                info["error"]["code"].asString().c_str(),
                info["error"]["message"].asString().c_str());
        }
        else
        {
            std::string sKind;
            std::string sId;

            if (info.isMember("kind"))
            {
                sKind = info["kind"].asString().c_str();
            }
            else
            {
                sKind = "Unknown";
            }
            if (info.isMember("id"))
            {
                sId = info["id"].asString().c_str();
            }
            else
            {
                sId = "Unknown";
            }

            _somiVLOG_INFO("Response kind : %s, id : %s ", sKind.c_str(), sId.c_str());
            bRet = true;
        }
    }
    else
    {
        _somiVLOG_WARN("unsupported response : %s", sResponse.c_str());
    }
    return bRet;
}

// use the same approach as in SomiStorageDisk::calcStudyPath
bool scugcs::getFileName(const std::string& sPath, std::string& sName, DcmDataset* dataSet)
{
    bool bRet = false;

    if (dataSet != nullptr)
    {
        const char* instanceUID = nullptr;
        const char* objectUID = nullptr;

        if (dataSet->findAndGetString(DCM_SOPInstanceUID, objectUID).good() && objectUID != nullptr)
        {
            // DBG
        }
        else
        {
            objectUID = sPath.c_str();
            _somiVLOG_DEBUG("Failed to get SOPInstanceUID, use %s instead", objectUID);
        }

        if (dataSet->findAndGetString(DCM_StudyInstanceUID, instanceUID).good() && instanceUID != nullptr)
        {
            std::string uid = instanceUID;
            char s[64];
            // calculate hash id based on study instance uid, lets be a very optimistic and allow 32768 * 512 studies
            snprintf(s, sizeof(s) - 1, "%03u", SuperFastHash(uid.c_str(), uid.length()) % 512);
            sName = (std::string) "studiesh" + std::filesystem::path::preferred_separator + s
                + std::filesystem::path::preferred_separator + instanceUID + std::filesystem::path::preferred_separator
                + objectUID;

            bRet = true;
        }
        if (bRet == false)
        {
            sName = sPath;
            _somiVLOG_DEBUG("Failed to get StudyInstanceUID, use %s instead", sPath.c_str());

            bRet = true;
        }
    }
    return bRet;
}

OFCondition scugcs::storeFile(const std::string& fname, uint64_t* pFileSize, T_DIMSE_DetectedCancelParameters* cancelParameters)
{
    _somiVLOG_DEBUG("scugcs::storeFile %s", fname.c_str());

    m_sFilePath = fname;
    return scu::storeFile(fname, pFileSize, cancelParameters);
}

OFCondition scugcs::store(
    DcmFileFormat* dfile, uint64_t fileSize, E_TransferSyntax ixfer, T_DIMSE_DetectedCancelParameters* cancelParameters)
{
    DcmDataset* dataSet = dfile->getDataset();
    OFCondition cond;

    cond = selectPrefferedTransferSyntax(dataSet, ixfer);
    if (cond.bad())
    {
        _somiVLOG_ERR("selectPrefferedTransferSyntax returns error: %s", cond.text());
        return cond;
    }

    cond = EC_IllegalParameter;
    std::string sFileName;

    E_TransferSyntax currentXfer = dataSet->getCurrentXfer();
    dfile->validateMetaInfo(currentXfer, EWM_updateMeta);
    Uint32 length = dfile->calcElementLength(currentXfer, EET_ExplicitLength);
    _somiVLOG_DEBUG("dicom content length %u", length);
    gcs_upload_context_t uploadCtx;
    uploadCtx.owner = this;
    uploadCtx.dff = dfile;
    uploadCtx.xfer = currentXfer;

    getFileName(m_sFilePath, sFileName, dataSet);

    // show info
    _somiVLOG_INFO("store object : %s to Storage : %s, Bucket : %s, Object name : %s, Token : %d bytes",
        m_sFilePath.c_str(),
        m_ProjectID.c_str(),
        m_Bucket.c_str(),
        sFileName.c_str(),
        (int) m_accessToken.size());

    CURL* curl = nullptr;
    CURLcode res;

    curl = curl_easy_init();
    if (curl)
    {
        struct curl_slist* curl_slistHeaders = nullptr;
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, "Content-Type: binary/octet-stream");

        char cHeader[8192];
        snprintf(cHeader, sizeof(cHeader) - 1, "Content-Length: %u", length);
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        snprintf(cHeader, sizeof(cHeader) - 1, "Authorization:  Bearer %s", m_accessToken.c_str());
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        //"https://www.googleapis.com/upload/storage/v1/b/[BUCKET_NAME]/o?uploadType=media&name=[OBJECT_NAME]"

        char cURL[8192];
        snprintf(cURL,
            sizeof(cURL) - 1,
            "https://www.googleapis.com/upload/storage/v1/b/%s/o?uploadType=media&name=%s",
            m_Bucket.c_str(),
            sFileName.c_str());

        _somiVLOG_DEBUG("cURL : %s", cURL);
        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkExpect(curl, curl_slistHeaders);
        checkSSL(curl, nullptr, true);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curl_slistHeaders);
        curl_easy_setopt(curl, CURLOPT_POST, 1);

        curl_easy_setopt(
            curl,
            CURLOPT_READFUNCTION,
            +[](void* dest, size_t size, size_t nmemb, void* userp) -> size_t
            {
                gcs_upload_context_t* pCtx = static_cast<gcs_upload_context_t*>(userp);
                return pCtx->owner->curlReadCallbackFunc(dest, size, nmemb, userp);
            });
        curl_easy_setopt(curl, CURLOPT_READDATA, &uploadCtx);

        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(length));
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &m_sResponse);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWrite_CallbackFunc_StdString);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        dfile->transferInit();
        res = curl_easy_perform(curl);
        dfile->transferEnd();
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        }
        else
        {
            updateStat(curl);

            // somiVLOG_INFO("response : %s", sResponse.c_str());
            if (checkResponse(m_sResponse))
            {
                cond = EC_Normal;
                // get stat
                double dSpeed, dTotal;
                curl_easy_getinfo(curl, CURLINFO_SPEED_UPLOAD_T, &dSpeed);
                curl_easy_getinfo(curl, CURLINFO_TOTAL_TIME, &dTotal);
                _somiVLOG_DEBUG("upload OK : %.4f bSec", dSpeed);
            }
            else
            {
                _somiVLOG_WARN("response : %s", m_sResponse.c_str());
                // TODO: parse response payload json to get more accurate error status
                // for now return one of standard errors to keep item in a queue
                cond = DUL_REQUESTASSOCIATIONFAILED;
            }
        }
        curl_slist_free_all(curl_slistHeaders);
        curl_easy_cleanup(curl);
    }
    else
    {
        _somiLOG_ERR("curl_easy_init() failed");
        cond = EC_InternalError;
    }

    return cond;
}

OFCondition scugcs::list(
    const std::string& sBucketName, [[maybe_unused]] unsigned int cancelAfterNResponses, SomiDcmWebListCallback* callback)
{
    OFCondition cond = EC_InternalError;

    //_somiLOG_DEBUG("scugcs::list call");

    CURL* curl = nullptr;
    CURLcode res;

    curl = curl_easy_init();
    if (curl)
    {
        struct curl_slist* curl_slistHeaders = nullptr;
        char cHeader[2048];
        snprintf(cHeader, sizeof(cHeader) - 1, "Authorization:  Bearer %s", m_accessToken.c_str());
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        char cURL[8192];
        if (sBucketName.empty())
        {
            // list buckets
            // GET https://www.googleapis.com/storage/v1/b?project=[PROJECT_NAME]
            snprintf(cURL, sizeof(cURL) - 1, "https://www.googleapis.com/storage/v1/b?project=%s", m_ProjectID.c_str());
        }
        else
        {
            // list objects
            // GET https://www.googleapis.com/storage/v1/b/bucket/o
            snprintf(cURL, sizeof(cURL) - 1, "https://www.googleapis.com/storage/v1/b/%s/o", sBucketName.c_str());
        }

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkExpect(curl, curl_slistHeaders);
        checkSSL(curl, nullptr, true);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curl_slistHeaders);
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWrite_CallbackFunc_StdString);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &m_sResponse);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        res = curl_easy_perform(curl);
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        }
        else
        {
            updateStat(curl);

            //_somiVLOG_INFO("response : %s", sResponse.c_str());
            if (checkResponse(m_sResponse))
            {
                Json::CharReaderBuilder rbuilder;
                std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
                Json::Value info;
                std::string errorbuffer;

                if (reader->parse(m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &info, &errorbuffer))
                {
                    Json::Value items = info["items"];
                    if (items.isArray())
                    {
                        for (Json::ArrayIndex i = 0; i < items.size(); i++)
                        {
                            std::string sVal = items[i].toStyledString().c_str();
                            if (callback != nullptr)
                            {
                                callback->callback(i, sVal);
                            }
                        }
                    }
                }
                cond = EC_Normal;
            }
        }
        curl_slist_free_all(curl_slistHeaders);
        curl_easy_cleanup(curl);
    }
    return cond;
}

OFCondition scugcs::findSCU([[maybe_unused]] DcmDataset& dset,
    [[maybe_unused]] const std::string& abstractSyntax,
    T_DIMSE_Priority priority,
    unsigned int cancelAfterNResponses,
    [[maybe_unused]] std::list<std::string>* overrideKeys,
    SomiDcmFindSCUCallback* callback)
{
    OFCondition cond = EC_InternalError;

    //_somiLOG_DEBUG("scugcs::findSCU call");

    SomiDcmFindSCUDefaultCallback defaultCallback(cancelAfterNResponses);
    chainLog(&defaultCallback);

    if (callback == nullptr)
    {
        callback = &defaultCallback;
    }
    // callback->setAssociation(m_assoc);
    // callback->setPresentationContextID(presId);

    CURL* curl = nullptr;
    CURLcode res;

    curl = curl_easy_init();
    if (curl)
    {
        struct curl_slist* curl_slistHeaders = nullptr;
        char cHeader[2048];
        snprintf(cHeader, sizeof(cHeader) - 1, "Authorization:  Bearer %s", m_accessToken.c_str());
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        // GET https://www.googleapis.com/storage/v1/b/bucket/o
        char cURL[8192];
        snprintf(cURL, sizeof(cURL) - 1, "https://www.googleapis.com/storage/v1/b/%s/o", m_Bucket.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkExpect(curl, curl_slistHeaders);
        checkSSL(curl, nullptr, true);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curl_slistHeaders);
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWrite_CallbackFunc_StdString);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &m_sResponse);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        res = curl_easy_perform(curl);
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        }
        else
        {
            updateStat(curl);

            //_somiVLOG_INFO("response : %s", sResponse.c_str());
            if (checkResponse(m_sResponse))
            {
                Json::CharReaderBuilder rbuilder;
                std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
                Json::Value info;
                std::string errorbuffer;

                T_DIMSE_C_FindRQ rq;
                rq.MessageID = 0;  // m_uiMoveOriginatorID;
                rq.Priority = priority;
                rq.DataSetType = DIMSE_DATASET_NULL;

                T_DIMSE_C_FindRSP rsp;
                rsp.MessageIDBeingRespondedTo = rq.MessageID;
                rsp.DimseStatus = STATUS_Success;
                rsp.DataSetType = DIMSE_DATASET_NULL;

                if (reader->parse(m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &info, &errorbuffer))
                {
                    Json::Value items = info["items"];
                    if (items.isArray())
                    {
                        // count = (int) items.size();
                        rsp.DataSetType = DIMSE_DATASET_PRESENT;
                        for (Json::ArrayIndex i = 0; i < items.size(); i++)
                        {
                            DcmDataset dcmitems;

                            std::string sVal = items[i]["name"].asString().c_str();
                            dcmitems.putAndInsertString(DCM_SOPInstanceUID, sVal.c_str());

                            // TODO: check i+1
                            callback->callback(&rq, i + 1 /*1*/, &rsp, &dcmitems);
                        }
                    }
                    else
                    {
                        int count = 0;  // TODO: check if...else logic
                        DcmDataset dcmitems;
                        callback->callback(&rq, count, &rsp, &dcmitems);
                    }
                }
                cond = EC_Normal;
            }
        }
        curl_slist_free_all(curl_slistHeaders);
        curl_easy_cleanup(curl);
    }
    return cond;
}

OFCondition scugcs::getSCU(DcmDataset* query,
    [[maybe_unused]] const std::string& abstractSyntax,
    T_DIMSE_Priority priority,
    SomiDcmGetSCUCallback* callback)
{
    // _somiLOG_DEBUG("scugcs::getSCU call");
    OFCondition cond = EC_InternalError;

    if (query == nullptr)
    {
        return EC_InvalidValue;
    }

    const char* ptr = nullptr;

    if (query->findAndGetString(DCM_MediaStorageSOPInstanceUID, ptr).bad())
    {
        return EC_InvalidValue;
    }

    SomiDcmGetSCUDefaultCallback defaultCallback;
    chainLog(&defaultCallback);

    if (callback == nullptr)
    {
        callback = &defaultCallback;
    }
    // callback->setAssociation(m_assoc);
    callback->setTimeout(m_acse_timeout);

    std::string sFileName = ptr;
    std::string sResponse;

    // show info
    _somiVLOG_INFO("Get object : %s, Storage : %s, Bucket : %s, Token : %d bytes",
        sFileName.c_str(),
        m_ProjectID.c_str(),
        m_Bucket.c_str(),
        (int) m_accessToken.size());

    CURL* curl = nullptr;
    CURLcode res;

    curl = curl_easy_init();
    if (curl)
    {
        struct curl_slist* curl_slistHeaders = nullptr;
        char cHeader[2048];  // { "Content-Type: application/json" };
        // curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);
        snprintf(cHeader, sizeof(cHeader) - 1, "Authorization:  Bearer %s", m_accessToken.c_str());
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        // GET https ://www.googleapis.com/storage/v1/b/bucket/o/object
        char cURL[8192];
        snprintf(cURL,
            sizeof(cURL) - 1,
            "https://www.googleapis.com/storage/v1/b/%s/o/%s?alt=media",
            m_Bucket.c_str(),
            sFileName.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkExpect(curl, curl_slistHeaders);
        checkSSL(curl, nullptr, true);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curl_slistHeaders);
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWrite_CallbackFunc_StdString);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sResponse);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        res = curl_easy_perform(curl);
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        }
        else
        {
            updateStat(curl);

            //_somiVLOG_INFO("response : %s", m_sResponse.c_str());

            if (sResponse.size() > 64)
            {
                DcmDataset items;
                int count = 1;

                T_DIMSE_C_GetRQ rq;
                rq.MessageID = 0;  // m_uiMoveOriginatorID;
                rq.Priority = priority;
                rq.DataSetType = DIMSE_DATASET_NULL;

                T_DIMSE_C_GetRSP rsp;
                rsp.MessageIDBeingRespondedTo = rq.MessageID;
                rsp.DimseStatus = STATUS_Success;
                rsp.DataSetType = DIMSE_DATASET_NULL;

                // TBD parse response
                callback->callback(&rq, count, &rsp);
                callback->callbackData(sResponse.c_str(), sResponse.size());
                cond = EC_Normal;
                m_sResponse = "EC_Normal";
            }
            else
            {
                m_sResponse = sResponse;
                if (checkResponse(m_sResponse))
                {
                    cond = EC_Normal;
                }
            }
        }
        curl_slist_free_all(curl_slistHeaders);
        curl_easy_cleanup(curl);
    }
    return cond;
}

OFCondition scugcs::echo()
{
    //_somiLOG_DEBUG("_scugcs::echo call");

    OFCondition cond = EC_InternalError;

    CURL* curl = nullptr;
    CURLcode res;

    curl = curl_easy_init();
    if (curl)
    {
        struct curl_slist* curl_slistHeaders = nullptr;
        char cHeader[2048];
        snprintf(cHeader, sizeof(cHeader) - 1, "Authorization:  Bearer %s", m_accessToken.c_str());
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        // GET www.googleapis.com/storage/v1/b?project=[PROJECT_NAME]"
        char cURL[8192];
        snprintf(cURL, sizeof(cURL) - 1, "https://www.googleapis.com/storage/v1/b?project=%s", m_ProjectID.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkExpect(curl, curl_slistHeaders);
        checkSSL(curl, nullptr, true);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curl_slistHeaders);
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWrite_CallbackFunc_StdString);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &m_sResponse);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        res = curl_easy_perform(curl);
        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        }
        else
        {
            updateStat(curl);

            //_somiVLOG_INFO("response : %s", sResponse.c_str());
            if (checkResponse(m_sResponse))
            {
                cond = EC_Normal;
            }
        }
        curl_slist_free_all(curl_slistHeaders);
        curl_easy_cleanup(curl);
    }
    return cond;
}

}
}