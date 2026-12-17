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

#include <somi/dicom/scugch.h>
#include <somi/utils/fsutils.h>
#include <somi/xmlRead.h>
#include <somi/representation/jsonreader.h>

#include <dcmtk/dcmnet/diutil.h>
#include <dcmtk/dcmdata/dcdeftag.h>

#include <json/reader.h>

namespace somi
{

namespace dicom
{

#define DEF_TIMEOUT_SEC 60

// new one, according to https://cloud.google.com/healthcare/docs/how-tos/v1alpha2-transition
#define DEF_GCH_URL "https://healthcare.googleapis.com/v1beta1/"

#define DEF_DATASET_NAME "GCHDEVEL02"
#define DEF_DICOM_STORE "NOVSYSSTORE04"

//////////////////////////////////////////////////////////////////////////
/* ---------------- class scugch ---------------- */
scugch::scugch(const SomiLogger& logger, scu_context&& ctx) : scuweb(logger, std::move(ctx))
{
    m_nBytesReceived = 0;
    m_nBytesSent = 0;
}

scugch::~scugch(void)
{
    scugch::close();
}

void scugch::close()
{
}

OFCondition scugch::openGCHSCU(std::unique_ptr<somi::net::Connection> conn,
    const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,
    std::optional<unsigned int> idx_local_device,
    std::optional<unsigned int> idx_remote_device)
{
    OFCondition cond = scu::open(std::move(conn), callingAddress, calledAddress, idx_local_device, idx_remote_device);
    if (cond.bad())
        return cond;

    startTimers();

    //_somiLOG_DEBUG("scugch::open call");

    if (!getAccessCredentials(m_calledAddress))
    {
        _somiVLOG_ERR("SomiDcmWebSCU::getAccessCredentials FAILED for %s", m_calledAddress.toString().c_str());
        return EC_IllegalParameter;
    }
    else
    {
        // # Only us-central1 is supported for now.
        // as stated in https://cloud.google.com/healthcare/docs/quickstart?authuser=1
        m_Location = "us-central1";

        // hardcoded
        m_Dataset = DEF_DATASET_NAME;
        m_Bucket = DEF_DICOM_STORE;

        // get user defined names from URL
        // gch://dataset/payg/dicom-stores/dcmpayg1

        if (m_calledAddress.path().components().size() >= 2)
        {
            m_Dataset = m_calledAddress.path().components()[1];
            if (m_calledAddress.path().components().size() >= 4)
            {
                m_Bucket = m_calledAddress.path().components()[3];
            }
            else
            {
                _somiLOG_WARN("default DICOMstore name used.");
            }
        }
        else
        {
            // error ?
            _somiLOG_WARN("default dataset and dicom-store name used.");
        }

        _somiVLOG_DEBUG(
            "scugch::open credentials : location = %s, projectID = %s, dataset = %s, DICOMstore = %s, token length=%d bytes",
            m_Location.c_str(),
            m_ProjectID.c_str(),
            m_Dataset.c_str(),
            m_Bucket.c_str(),
            (int) m_accessToken.length());

        return EC_Normal;
    }
}

// TBD ref
void progressCallback(void* callbackData, T_DIMSE_StoreProgress* progress, T_DIMSE_C_StoreRQ* /*req*/);

/*
 * This function will read all the information from the given file,
 * figure out a corresponding presentation context which will be used
 * to transmit the information over the network to the SCP, and it
 * will finally initiate the transmission of all data to the SCP.
 *
 * Parameters:
 *   dataSet - [in] DcmDataset object
 */

OFCondition scugch::store(DcmDataset* dataSet,
    [[maybe_unused]] uint64_t fileSize,
    [[maybe_unused]] E_TransferSyntax ixfer,
    [[maybe_unused]] T_DIMSE_DetectedCancelParameters* cancelParameters)
{
    _somiVLOG_DEBUG("scugch::store %s", m_sFilePath.c_str());

    if (dataSet == nullptr)
        return EC_IllegalParameter;

    std::unique_ptr<somi::data::object> mo = std::make_unique<somi::data::object>(dataSet);

    OFCondition cond = prepareDataForTransfer(mo);
    if (cond.bad())
        return cond;

    if (mo == nullptr || mo->getDset() == nullptr)
    {
        // сценарий удалил из контекста данные для отправки
        return DIMSE_BADDATA;
    }

    if (mo->rejected())
    {
        // в сценарии был вызван метод dicom:reject()
        // TODO: возвращается недостаточно информативный код ошибки, поменять
        return DIMSE_BADDATA;
    }

    // забираем указатель на актуальные данные
    dataSet = mo->getDset();

    DIC_UI sopClass;
    DIC_UI sopInstance;
    OFCondition cond = EC_Normal;

    // figure out which SOP class and SOP instance is encapsulated in the file
    if (!DU_findSOPClassAndInstanceInDataSet(
            dataSet, sopClass, sizeof(sopClass), sopInstance, sizeof(sopInstance), m_correctUIDPadding))
    {
        _somiLOG_ERR("No SOP Class & Instance UIDs");
        return DIMSE_BADDATA;
    }

    // stage 1
    if (!isDatasetAvailable(m_Dataset))
    {
        if (!createDataSet())
        {
            _somiVLOG_ERR("FAILED to create dataset %s#%s", m_ProjectID.c_str(), m_Dataset.c_str());
            cond = EC_DirectoryDoesNotExist;
        }
    }
    else
    {
        _somiVLOG_DEBUG("dataset %s is OK", m_Dataset.c_str());
    }

    if (cond != EC_DirectoryDoesNotExist)
    {
        // stage 2
        if (!isDICOMStoreAvailable(m_Bucket))
        {
            _somiVLOG_DEBUG("DICOMStore %s is not available.", m_Bucket.c_str());
            if (!createDICOMStore(m_Bucket))
            {
                _somiVLOG_ERR("FAILED to create DICOMstore %s#%s|%s", m_ProjectID.c_str(), m_Dataset.c_str(), m_Bucket.c_str());
                cond = EC_CouldNotGenerateFilename;
            }
        }
        else
        {
            _somiVLOG_DEBUG("bucket %s is OK", m_Bucket.c_str());
        }
    }

    if (cond != EC_CouldNotGenerateFilename)
    {
        // stage 3
        bool bPreProc = false;  // 'preprocessing required' flag
#if !defined(SCU_DISABLE_CODECS) && !defined(SCU_DISABLE_CLASSMANAGER)
        E_TransferSyntax oldSyntax = dataSet->getCurrentXfer();
        cond = selectPrefferedTransferSyntax(dataSet, ixfer);
        if (cond.bad())
        {
            _somiVLOG_ERR("selectPrefferedTransferSyntax returns error: %s", cond.text());
            return cond;
        }
        bPreProc = (oldSyntax != dataSet->getCurrentXfer());  // syntax has been changed
#endif
        // check if we have some pre-processing
        if (m_bHasAutomationParams)
        {
            bPreProc = true;
        }

        if (!insertData(m_Bucket, dataSet, bPreProc))
        {
            _somiVLOG_ERR(
                "FAILED to insert DICOM instance to %s#%s|%s", m_ProjectID.c_str(), m_Dataset.c_str(), m_Bucket.c_str());
            cond = EC_CouldNotCreateTemporaryFile;
        }
        else
        {
            cond = EC_Normal;
            _somiLOG_DEBUG("scugch::store OK");
        }
    }
    else
    {
        _somiVLOG_ERR("scugch::store %s#%s|%s FAILED", m_ProjectID.c_str(), m_Dataset.c_str(), m_Bucket.c_str());
    }
    return cond;
}

//////////////////////////////////////////////////////////////////////////
// callbacks

// response writer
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

void scugch::createDatasetPath(std::string& sDataset) const
{
    sDataset = "projects/";
    sDataset += m_ProjectID;
    sDataset += "/locations/";
    sDataset += m_Location;
    sDataset += "/datasets";
}

// https://healthcare.googleapis.com/v1alpha/projects/dcsegchdev01/locations/us-central1/datasets?access_token=XXX
bool scugch::isDatasetAvailable(const std::string& sDataset)
{
    bool bRet = false;

    CURL* curl = nullptr;
    CURLcode res;

    curl = curl_easy_init();
    if (curl)
    {
        std::string sDataSetPath;
        createDatasetPath(sDataSetPath);

        char cURL[8192];
        snprintf(cURL, sizeof(cURL) - 1, "%s%s?access_token=%s", DEF_GCH_URL, sDataSetPath.c_str(), m_accessToken.c_str());
        m_sResponse.clear();

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkSSL(curl, nullptr, true);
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

            Json::CharReaderBuilder rbuilder;
            std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
            Json::Value info;
            std::string errorbuffer;

            if (reader->parse(m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &info, &errorbuffer))
            {
                if (info.isMember("datasets"))
                {
                    Json::Value datasets;
                    datasets = info["datasets"];
                    if (datasets.isArray())
                    {
                        sDataSetPath += "/";
                        sDataSetPath += sDataset;

                        for (Json::ArrayIndex i = 0; i < datasets.size(); i++)
                        {
                            std::string sVal = datasets[i]["name"].asString().c_str();
                            if (sVal == sDataSetPath)
                            {
                                bRet = true;
                                break;
                            }
                        }
                    }
                }
                else if (info.isMember("error"))
                {
                    _somiVLOG_ERR("FAILED : %s", getErrorInfo(info).c_str());
                }
            }
        }
        curl_easy_cleanup(curl);
    }
    else
    {
        _somiLOG_ERR("curl_easy_init() failed");
    }
    return bRet;
}

// curl -X POST --data ''
// https://healthcare.googleapis.com/v1alpha/projects/${PROJECT_ID}/locations/${LOCATION}/datasets?access_token=${TOKEN}&dataset_id=${DATASET}
bool scugch::createDataSet()
{
    bool bRet = false;

    CURL* curl = nullptr;
    CURLcode res;

    // somiVLOG_DEBUG("scugch::createDataSet - %s", m_Dataset.c_str());

    curl = curl_easy_init();
    if (curl)
    {
        struct curl_slist* curl_slistHeaders = nullptr;
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, "Content-Type: application/x-www-form-urlencoded");
        m_sResponse.clear();

        std::string sPayload;
        char cHeader[512];
        snprintf(cHeader, sizeof(cHeader) - 1, "Content-Length: %d", (int) sPayload.size());
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        std::string sDataSetPath;
        createDatasetPath(sDataSetPath);

        char cURL[8192];
        snprintf(cURL,
            sizeof(cURL) - 1,
            "%s%s?access_token=%s&dataset_id=%s",
            DEF_GCH_URL,
            sDataSetPath.c_str(),
            m_accessToken.c_str(),
            m_Dataset.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkExpect(curl, curl_slistHeaders);
        checkSSL(curl, nullptr, true);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curl_slistHeaders);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, sPayload.length());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "");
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

            Json::CharReaderBuilder rbuilder;
            std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
            Json::Value info;
            std::string errorbuffer;

            // bRet = checkResponse(m_sResponse);
            if (reader->parse(m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &info, &errorbuffer))
            {
                if (info.isMember("error"))
                {
                    _somiVLOG_ERR("FAILED : %s", getErrorInfo(info).c_str());
                }
                else
                {
                    // sDataSetPath += "/";
                    // sDataSetPath += m_Dataset;

                    std::string sVal = info["name"].asString().c_str();

                    _somiVLOG_DEBUG("Dataset created : %s", sVal.c_str());
                    bRet = true;
                }
            }
        }
        curl_slist_free_all(curl_slistHeaders);
        curl_easy_cleanup(curl);
    }
    else
    {
        _somiLOG_ERR("curl_easy_init() failed");
    }
    return bRet;
}

bool scugch::checkResponse(const std::string& sResponse)
{
    _somiVLOG_DEBUG("Response : %s", sResponse.c_str());
    return false;
}

// https://healthcare.googleapis.com/v1alpha/projects/${PROJECT_ID}/locations/${LOCATION}/datasets/${DATASET}/dicomStores?access_token=${TOKEN}
bool scugch::isDICOMStoreAvailable(const std::string& sStore)
{
    bool bRet = false;

    CURL* curl = nullptr;
    CURLcode res;

    curl = curl_easy_init();
    if (curl)
    {
        std::string sDataSetPath;
        createDatasetPath(sDataSetPath);
        m_sResponse.clear();

        char cURL[8192];
        snprintf(cURL,
            sizeof(cURL) - 1,
            "%s%s/%s/dicomStores?access_token=%s",
            DEF_GCH_URL,
            sDataSetPath.c_str(),
            m_Dataset.c_str(),
            m_accessToken.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkSSL(curl, nullptr, true);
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

            Json::CharReaderBuilder rbuilder;
            std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
            Json::Value info;
            std::string errorbuffer;

            // bRet = checkResponse(m_sResponse);

            if (reader->parse(m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &info, &errorbuffer))
            {
                if (info.isMember("dicomStores"))
                {
                    Json::Value datasets;
                    datasets = info["dicomStores"];
                    if (datasets.isArray())
                    {
                        sDataSetPath += "/";
                        sDataSetPath += m_Dataset;
                        sDataSetPath += "/dicomStores/";
                        sDataSetPath += sStore;

                        for (Json::ArrayIndex i = 0; i < datasets.size(); i++)
                        {
                            std::string sVal = datasets[i]["name"].asString().c_str();

                            if (sVal == sDataSetPath)
                            {
                                bRet = true;
                                break;
                            }
                        }
                    }
                }
                else if (info.isMember("error"))
                {
                    _somiVLOG_ERR("FAILED : %s", getErrorInfo(info).c_str());
                }
            }
        }
        curl_easy_cleanup(curl);
    }
    else
    {
        _somiLOG_ERR("curl_easy_init() failed");
    }
    return bRet;
}

// curl -X POST --data ''
// https://healthcare.googleapis.com/v1alpha/projects/${PROJECT_ID}/locations/${LOCATION}/datasets/${DATASET}/dicomStores?access_token=${TOKEN}&dicom_store_id=${DICOMSTORE}
bool scugch::createDICOMStore(const std::string& sStore)
{
    bool bRet = false;

    CURL* curl = nullptr;
    CURLcode res;

    curl = curl_easy_init();
    if (curl)
    {
        struct curl_slist* curl_slistHeaders = nullptr;
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, "Content-Type: application/x-www-form-urlencoded");
        m_sResponse.clear();

        std::string sPayload;
        char cHeader[512];
        snprintf(cHeader, sizeof(cHeader) - 1, "Content-Length: %d", (int) sPayload.size());
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        std::string sDataSetPath;
        createDatasetPath(sDataSetPath);

        char cURL[8192];
        snprintf(cURL,
            sizeof(cURL) - 1,
            "%s%s/%s/dicomStores?access_token=%s&dicom_store_id=%s",
            DEF_GCH_URL,
            sDataSetPath.c_str(),
            m_Dataset.c_str(),
            m_accessToken.c_str(),
            sStore.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkExpect(curl, curl_slistHeaders);
        checkSSL(curl, nullptr, true);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curl_slistHeaders);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, sPayload.length());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "");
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

            Json::CharReaderBuilder rbuilder;
            std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
            Json::Value info;
            std::string errorbuffer;

            // bRet = checkResponse(m_sResponse);
            if (reader->parse(m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &info, &errorbuffer))
            {
                if (info.isMember("error"))
                {
                    _somiVLOG_ERR("FAILED : %s", getErrorInfo(info).c_str());
                }
                else
                {
                    std::string sVal = info["name"].asString().c_str();
                    _somiVLOG_DEBUG("Store created : %s", sVal.c_str());
                    bRet = true;
                }
            }
        }
        curl_slist_free_all(curl_slistHeaders);
        curl_easy_cleanup(curl);
    }
    else
    {
        _somiLOG_ERR("curl_easy_init() failed");
    }
    return bRet;
}

OFCondition scugch::storeFile(const std::string& fname, uint64_t* pFileSize, T_DIMSE_DetectedCancelParameters* cancelParameters)
{
    _somiVLOG_DEBUG("scugch::storeFile %s", fname.c_str());

    m_sFilePath = fname;

    return scuweb::storeFile(fname, pFileSize, cancelParameters);
}

// stowrs - url https
// ://healthcare.googleapis.com/v1alpha/projects/${PROJECT_ID}/locations/${LOCATION}/datasets/${DATASET}/dicomStores/${DICOMSTORE}/dicomWeb/studies?access_token=${TOKEN}
// mydicomfile.dcm
bool scugch::insertData(const std::string& sStore, DcmDataset* dataSet, bool bPreProc)
{
    std::string sPayload;
    bool bRet = false;

    CURL* curl = nullptr;
    CURLcode res;
    std::string tmpFileName = m_sFilePath;

    if (bPreProc)
    {
        tmpFileName = somi::fsutil::getTempFileName(getWorkPath());
        if (dataSet->saveFile(tmpFileName.c_str(), dataSet->getOriginalXfer(), EET_ExplicitLength) != EC_Normal)
        {
            _somiVLOG_ERR("savePayload FAILED : %s", tmpFileName.c_str());
            return false;
        }
    }

    sPayload = "\r\n--DCMESSAGEBOUNDARY\r\nContent-Type: application/dicom\r\n\r\n";  // header
    sPayload += getFileContents(tmpFileName);
    sPayload += "\r\n--DCMESSAGEBOUNDARY--\r\n";  // footer

    curl = curl_easy_init();
    if (curl)
    {
        struct curl_slist* curl_slistHeaders = nullptr;
        curl_slistHeaders = curl_slist_append(
            curl_slistHeaders, "Content-Type: multipart/related; type=application/dicom; boundary=DCMESSAGEBOUNDARY");
        m_sResponse.clear();

        char cHeader[512];
        snprintf(cHeader, sizeof(cHeader) - 1, "Content-Length: %d", (int) sPayload.size());
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        std::string sDataSetPath;
        createDatasetPath(sDataSetPath);

        char cURL[8192];
        snprintf(cURL,
            sizeof(cURL) - 1,
            "%s%s/%s/dicomStores/%s/dicomWeb/studies?access_token=%s",
            DEF_GCH_URL,
            sDataSetPath.c_str(),
            m_Dataset.c_str(),
            sStore.c_str(),
            m_accessToken.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkExpect(curl, curl_slistHeaders);
        checkSSL(curl, nullptr, true);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curl_slistHeaders);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, sPayload.length());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, sPayload.c_str());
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

            Json::CharReaderBuilder rbuilder;
            std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
            Json::Value info;
            std::string errorbuffer;

            if (reader->parse(m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &info, &errorbuffer))
            {
                if (info.isMember("error"))
                {
                    _somiVLOG_ERR("FAILED : %s", getErrorInfo(info).c_str());
                }
            }
            else
            {
                bRet = checkResponseXML(m_sResponse);
            }
        }
        curl_slist_free_all(curl_slistHeaders);
        curl_easy_cleanup(curl);
    }
    else
    {
        _somiLOG_ERR("curl_easy_init() failed");
    }

    if (bPreProc && tmpFileName.length() && somi::fsutil::pathExists(tmpFileName))
    {
        ::unlink(tmpFileName.c_str());
    }

    return bRet;
}

std::string scugch::getErrorInfo(Json::Value& info)
{
    std::string sRet;

    sRet = info["error"]["message"].asString().c_str();
    sRet += " ( code : ";
    sRet += info["error"]["code"].asString().c_str();
    sRet += " )";
    return sRet;
}

bool scugch::checkResponseXML(const std::string& sResponse)
{
    bool bRet = false;

    XmlDocument doc(sResponse.c_str(), sResponse.length());
    if (doc)
    {
        XmlNode root(doc);
        if (root && root.isName("NativeDicomModel"))
        {
            XmlNode stnode = root.firstChild();
            while (stnode)
            {
                if (stnode.isName("DicomAttribute"))
                {
                    std::string sVal = stnode.getAttribute("tag").c_str();
                    int nTag = std::stoi(sVal);
                    if (nTag == 81190)  // 00081190
                    {
                        // we got RetrieveURL tag, so everything is OK
                        bRet = true;
                        break;
                    }
                }
                stnode = stnode.nextSibling();
            }
        }
    }
    return bRet;
}

OFCondition scugch::echo()
{
    //_somiLOG_DEBUG("scugch::echo call");

    OFCondition cond = EC_InternalError;

    if (!isDatasetAvailable(m_Dataset))
    {
        if (createDataSet())
        {
            cond = EC_Normal;
        }
    }
    else
    {
        cond = EC_Normal;
    }
    return cond;
}

/// https://healthcare.googleapis.com/v1alpha2/projects/dcsegchdev01/locations/us-central1/datasets?access_token=XXX
/// https://healthcare.googleapis.com/v1alpha2/projects/${PROJECT_ID}/locations/${LOCATION}/datasets/${DATASET}/dicomStores?access_token=${TOKEN}
/// https://healthcare.googleapis.com/v1alpha2/projects/${PROJECT_ID}/locations/${LOCATION}/datasets/${DATASET}/dicomStores/${DICOMSTORE}/dicomWeb/instances?access_token=${TOKEN}

OFCondition scugch::list(
    const std::string& sBucketName, [[maybe_unused]] unsigned int cancelAfterNResponses, SomiDcmWebListCallback* callback)
{
    OFCondition cond = EC_InternalError;
    CURL* curl = nullptr;
    CURLcode res;

    // somiVLOG_DEBUG("scugch::list - %s", sBucketName.c_str());

    curl = curl_easy_init();
    if (curl)
    {
        std::string sItemName;
        std::string sDataSetPath;

        createDatasetPath(sDataSetPath);

        char cURL[8192];
        if (sBucketName.empty())
        {
            snprintf(cURL, sizeof(cURL) - 1, "%s%s?access_token=%s", DEF_GCH_URL, sDataSetPath.c_str(), m_accessToken.c_str());
            sItemName = "datasets";
        }
        else  // try parsing dataset/dicomstore
        {
            // get user defined names
            size_t pos = sBucketName.find_last_of("/");
            if (pos != std::string::npos)
            {
                std::string sBucket = sBucketName;

                sBucket = sBucket.erase(pos);
                std::string sDicomStore = sBucketName.substr(pos + 1);
                snprintf(cURL,
                    sizeof(cURL) - 1,
                    "%s%s/%s/dicomStores/%s/dicomWeb/instances?access_token=%s",
                    DEF_GCH_URL,
                    sDataSetPath.c_str(),
                    sBucket.c_str(),
                    sDicomStore.c_str(),
                    m_accessToken.c_str());
                sItemName = "";
            }
            else
            {
                snprintf(cURL,
                    sizeof(cURL) - 1,
                    "%s%s/%s/dicomStores?access_token=%s",
                    DEF_GCH_URL,
                    sDataSetPath.c_str(),
                    sBucketName.c_str(),
                    m_accessToken.c_str());
                sItemName = "dicomStores";
            }
        }
        m_sResponse.clear();

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkSSL(curl, nullptr, true);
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

            Json::CharReaderBuilder rbuilder;
            std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
            Json::Value info;
            std::string errorbuffer;

            if (m_sResponse.length() > 0)
            {
                if (reader->parse(m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &info, &errorbuffer))
                {
                    if (info.empty())
                    {
                        _somiLOG_DEBUG("No dataset in response");
                    }
                    else
                    {
                        if (info.isArray())
                        {
                            if (sItemName.empty())
                            {
                                for (Json::ArrayIndex i = 0; i < info.size(); i++)
                                {
                                    std::string sVal = info[i].toStyledString().c_str();
                                    if (callback != nullptr)
                                    {
                                        callback->callback(i, sVal);
                                    }
                                }
                            }
                        }
                        else
                        {
                            if (info.isMember(sItemName.c_str()))
                            {
                                Json::Value datasets;
                                datasets = info[sItemName.c_str()];
                                if (datasets.isArray())
                                {
                                    for (Json::ArrayIndex i = 0; i < datasets.size(); i++)
                                    {
                                        std::string sVal = datasets[i].toStyledString().c_str();
                                        if (callback != nullptr)
                                        {
                                            callback->callback(i, sVal);
                                        }
                                    }
                                }
                            }
                            else if (info.isMember("error"))
                            {
                                _somiVLOG_ERR("FAILED : %s", getErrorInfo(info).c_str());
                            }
                        }
                    }
                    cond = EC_Normal;
                }
                else
                {
                    _somiVLOG_ERR("FAILED : %s", errorbuffer.c_str());
                    cond = EC_Normal;
                }
            }
            else
            {
                _somiLOG_DEBUG("No dataset in response");
                cond = EC_Normal;
            }
        }
        curl_easy_cleanup(curl);
    }
    else
    {
        _somiLOG_ERR("curl_easy_init() failed");
    }
    return cond;
}

/////////////////////////////////////////////////////////////////////////
// curl -X GET
// https://healthcare.googleapis.com/v1alpha/projects/${PROJECT_ID}/locations/${LOCATION}/datasets/${DATASET}/dicomStores/${DICOMSTORE}/dicomWeb/instances?access_token=${TOKEN}

OFCondition scugch::findSCU(DcmDataset& dset,
    [[maybe_unused]] const std::string& abstractSyntax,
    T_DIMSE_Priority priority,
    unsigned int cancelAfterNResponses,
    [[maybe_unused]] std::list<std::string>* overrideKeys,
    SomiDcmFindSCUCallback* callback)
{
    OFCondition cond = EC_InternalError;

    CURL* curl = nullptr;
    CURLcode res;

    SomiDcmFindSCUDefaultCallback defaultCallback(cancelAfterNResponses);
    chainLog(&defaultCallback);

    if (callback == nullptr)
    {
        callback = &defaultCallback;
    }
    // callback->setAssociation(m_assoc);
    // callback->setPresentationContextID(presId);

    curl = curl_easy_init();
    if (curl)
    {
        std::string sDataSetPath;
        createDatasetPath(sDataSetPath);
        m_sResponse.clear();

        char cURL[8192];
        snprintf(cURL,
            sizeof(cURL) - 1,
            "%s%s/%s/dicomStores/%s/dicomWeb/instances?access_token=%s",
            DEF_GCH_URL,
            sDataSetPath.c_str(),
            m_Dataset.c_str(),
            m_Bucket.c_str(),
            m_accessToken.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        checkSSL(curl, nullptr, true);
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

            T_DIMSE_C_FindRQ rq;
            rq.MessageID = 0;  // m_nMoveOriginatorID;
            rq.Priority = priority;
            rq.DataSetType = DIMSE_DATASET_NULL;

            T_DIMSE_C_FindRSP rsp;
            rsp.MessageIDBeingRespondedTo = rq.MessageID;
            rsp.DimseStatus = STATUS_Success;
            rsp.DataSetType = DIMSE_DATASET_NULL;

            bool empty_response = true;
            Json::Value response;
            std::string errorbuffer;

            try
            {
                Json::CharReaderBuilder rbuilder;
                std::unique_ptr<Json::CharReader> const json_reader(rbuilder.newCharReader());
                if (json_reader->parse(
                        m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &response, &errorbuffer))
                {
                    if (response.isArray())
                    {
                        for (Json::ArrayIndex i = 0; i < response.size(); i++)
                        {
                            DcmFileFormat fileformat;

                            somi::repr::DicomJsonReader djreader;
                            E_TransferSyntax xfer;

                            cond = djreader.readJsonDocument(response[i], fileformat, xfer, true);

                            if (cond.good())
                            {
                                rsp.DataSetType = DIMSE_DATASET_PRESENT;
                                callback->callback(&rq, i, &rsp, fileformat.getDataset());
                                empty_response = false;
                            }
                            else
                            {
                                _somiVLOG_WARN("Failed to parse dicom/json document '%s', %i: %s", cURL, (int) i, cond.text());
                                break;
                            }
                        }
                    }
                }
            }
            catch (const std::exception& ex)
            {
                _somiVLOG_WARN("Failed to parse dicom/json response '%s': %s", cURL, ex.what());
                cond = EC_SOMI_JSONParseError;
            }

            if (empty_response)
            {
                DcmDataset items;
                callback->callback(&rq, 0, &rsp, &items);
                cond = EC_Normal;
            }
        }
        curl_easy_cleanup(curl);
    }
    else
    {
        _somiLOG_ERR("curl_easy_init() failed");
    }
    return cond;
}

OFCondition scugch::getSCU(DcmDataset* query,
    [[maybe_unused]] const std::string& abstractSyntax,
    T_DIMSE_Priority priority,
    SomiDcmGetSCUCallback* callback)
{
    //_somiLOG_DEBUG("scugch::getSCU call");

    CURL* curl = nullptr;
    CURLcode res;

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

    std::string sObjectName = ptr;
    std::string sResponse;

    // show info
    _somiVLOG_INFO("Get object : %s, Storage : %s, Bucket : %s, Token : %d bytes",
        sObjectName.c_str(),
        m_ProjectID.c_str(),
        m_Bucket.c_str(),
        (int) m_accessToken.size());

    SomiDcmGetSCUDefaultCallback defaultCallback;
    chainLog(&defaultCallback);

    if (callback == nullptr)
    {
        callback = &defaultCallback;
    }
    //    callback->setAssociation(m_assoc);
    callback->setTimeout(m_acse_timeout);

    curl = curl_easy_init();
    if (curl)
    {
        std::string sDataSetPath;
        createDatasetPath(sDataSetPath);
        m_sResponse.clear();

        char cURL[8192];
        snprintf(cURL,
            sizeof(cURL) - 1,
            "%s%s/%s/dicomStores/%s/dicomWeb/instances/%s?access_token=%s",
            DEF_GCH_URL,
            sDataSetPath.c_str(),
            m_Dataset.c_str(),
            m_Bucket.c_str(),
            sObjectName.c_str(),
            m_accessToken.c_str());

        struct curl_slist* curl_slistHeaders = nullptr;
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, "Accept: multipart/related; type=image/jpeg");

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

            if (sResponse.size() > 64)
            {
                DcmDataset items;
                int count = 1;

                T_DIMSE_C_GetRQ rq;
                // rq.MessageID = m_uiMoveOriginatorID;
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
                Json::CharReaderBuilder rbuilder;
                std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
                Json::Value info;
                std::string errorbuffer;

                if (reader->parse(m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &info, &errorbuffer))
                {
                    cond = EC_Normal;
                }
                else
                {
                    checkResponse(m_sResponse);
                }
            }
        }
        curl_slist_free_all(curl_slistHeaders);
        curl_easy_cleanup(curl);
    }
    else
    {
        _somiLOG_ERR("curl_easy_init() failed");
    }
    return cond;
}

}
}