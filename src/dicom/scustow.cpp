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

#include <somi/dicom/scustow.h>
#include <somi/dicom/dcfilefo.h>
#include <somi/dicom/error.h>
#include <somi/xmlRead.h>

#include <dcmtk/dcmdata/dcostrmb.h>
#include <dcmtk/dcmdata/dcwcache.h>
#include <dcmtk/dcmdata/dcdeftag.h>

#include <json/reader.h>

#define DEF_TIMEOUT_SEC 60

namespace somi
{

namespace dicom
{

// POST https ://dicomweb.myhospital.com/studies/2.25.329800735698586629295641978511506172918
// Content - Type : multipart / related; type = application / dicom + xml; boundary = MESSAGEBOUNDARY

//////////////////////////////////////////////////////////////////////////
/* ---------------- class scustow ---------------- */
scustow::scustow(const SomiLogger& logger, scu_context&& ctx) : scuweb(logger, std::move(ctx))
{
    m_nBytesReceived = 0;
    m_nBytesSent = 0;
}

scustow::~scustow(void)
{
    scustow::close();
}

void scustow::close()
{
}

OFCondition scustow::openSTOWSCU(std::unique_ptr<somi::net::Connection> conn,
    const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,
    std::optional<unsigned int> idx_local_device,
    std::optional<unsigned int> idx_remote_device)
{
    OFCondition cond = scu::open(std::move(conn), callingAddress, calledAddress, idx_local_device, idx_remote_device);
    if (cond.bad())
        return cond;

    startTimers();

    // we may send data w\o credentials, so suppress extra messages
    getAccessCredentials(m_calledAddress, true);

    return EC_Normal;
}

// TBD ref
void progressCallback(void* callbackData, T_DIMSE_StoreProgress* progress, T_DIMSE_C_StoreRQ* /*req*/);

OFCondition scustow::store(
    DcmDataset* dataSet, uint64_t fileSize, E_TransferSyntax ixfer, T_DIMSE_DetectedCancelParameters* cancelParameters)
{
    _somiVLOG_DEBUG("scustow::store %s", m_sFilePath.c_str());

    OFCondition cond;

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

    cond = selectPrefferedTransferSyntax(dataSet, ixfer);
    if (cond.bad())
    {
        _somiVLOG_ERR("selectPrefferedTransferSyntax returns error: %s", cond.text());
        return cond;
    }

    cond = insertStowData(dataSet);
    if (!cond.good())
    {
        _somiVLOG_ERR("FAILED to insert DICOM instance to %s : %s", m_Bucket.c_str(), cond.text());
        cond = EC_Uploaderror;
    }
    else
    {
        cond = EC_Normal;
        _somiLOG_DEBUG("scustow::store OK");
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
    //((std::string*)stg)->append(reinterpret_cast<char*>(contents), size * nmemb);
    int nTotal = size * nmemb;
    if (nTotal > 0)
    {
        *stg += reinterpret_cast<char*>(contents);
    }

    return nTotal;
}

// sender reader
static const std::string s_msg_header = "\r\n--DCMESSAGEBOUNDARY\r\nContent-Type: application/dicom\r\n\r\n";  // header
static const std::string s_msg_footer = "\r\n--DCMESSAGEBOUNDARY--\r\n";                                       // footer

struct web_upload_context_t
{
    DcmDataset* dset;
    uint64_t nHeaderDone, nFooterDone, nBodyDone;
    bool isWritten;
    E_TransferSyntax xfer;
    scustow* owner;

    web_upload_context_t() : xfer(EXS_Unknown)
    {
        dset = nullptr;
        nHeaderDone = 0;
        nFooterDone = 0;
        nBodyDone = 0;
        isWritten = false;
        owner = nullptr;
    }
};

bool scustow::progressReport(int stage, int nBytesTotal, int nBytesDone, const std::string& sReport)
{
    bool bRet = true;
    _somiVLOG_DEBUG("Progress : %s, Left %d, done %d of %d", sReport.c_str(), stage, nBytesDone, nBytesTotal);
    return bRet;
}

size_t scustow::curlReadCallbackFunc(void* dest, size_t size, size_t nmemb, void* userp)
{
    size_t nBytesDone = 0;
    if (userp != nullptr)
    {
        auto pCtx = reinterpret_cast<web_upload_context_t*>(userp);
        const size_t nBufferSize = size * nmemb;
        if (pCtx->nHeaderDone < s_msg_header.size())
        {
            size_t n
                = s_msg_header.size() - pCtx->nHeaderDone < nBufferSize ? s_msg_header.size() - pCtx->nHeaderDone : nBufferSize;
            memcpy(dest, s_msg_header.c_str() + pCtx->nHeaderDone, n);
            pCtx->nHeaderDone += n;
            _somiVLOG_DEBUG("Send header, %zu bytes of %zu", n, s_msg_header.size());
            return n;
        }
        if (pCtx->isWritten && pCtx->nFooterDone < s_msg_footer.size())
        {
            size_t n
                = s_msg_footer.size() - pCtx->nFooterDone < nBufferSize ? s_msg_footer.size() - pCtx->nFooterDone : nBufferSize;
            memcpy(dest, s_msg_footer.c_str() + pCtx->nFooterDone, n);
            pCtx->nFooterDone += n;
            _somiVLOG_DEBUG("Send footer, %zu bytes of %zu", n, s_msg_footer.size());
            return n;
        }
        if (!pCtx->isWritten)
        {
            DcmOutputBufferStream outBuf(dest, nBufferSize);
            DcmWriteCache wcache;
            auto cond = dff.write(
                outBuf, pCtx->xfer, EET_ExplicitLength, &wcache, EGL_recalcGL, EPD_noChange, 0, 0, 0, EWM_updateMeta);
            if (cond == EC_Normal || cond == EC_StreamNotifyClient)
            {
                void* readBuf = nullptr;
                offile_off_t length;
                outBuf.flushBuffer(readBuf, length);
                nBytesDone = static_cast<size_t>(length);
                pCtx->nBodyDone += nBytesDone;
                pCtx->isWritten = (cond == EC_Normal);
                if (pCtx->isWritten)
                {
                    _somiVLOG_DEBUG("The body has been sent, %" PRIu64 " bytes", pCtx->nBodyDone);
                }
            }
            else
            {
                _somiVLOG_ERR("Write to stream FAILED : %s", cond.text());
                nBytesDone = 0;
            }
        }
    }
    return nBytesDone;
}

// return 0 if no more data left to deliver
static size_t CurlRead_CallbackFunc(void* dest, size_t size, size_t nmemb, void* userp)
{
    auto pCtx = reinterpret_cast<web_upload_context_t*>(userp);
    // call the handler in the context of the owner to have access to logging macros.
    return pCtx->owner->curlReadCallbackFunc(dest, size, nmemb, userp);
}

//////////////////////////////////////////////////////////////////////////
bool scustow::checkResponse(const std::string& sResponse)
{
    _somiVLOG_DEBUG("Response : %s", sResponse.c_str());
    return false;
}

OFCondition scustow::storeFile(
    const std::string& fname, uint64_t* pFileSize, T_DIMSE_DetectedCancelParameters* cancelParameters)
{
    _somiVLOG_DEBUG("scustow::storeFile %s", fname.c_str());

    m_sFilePath = fname;
    return scu::storeFile(fname, pFileSize, cancelParameters);
}

std::string scustow::getHttpUrl()
{
    // check if we have dicomwebs:// or dicomweb://, replace with http:// or https://
    // because curl does not support 'dicomweb' protocol
    for (auto& t : { std::tuple{ somi::net::Scheme::Type::dicomwebs, somi::net::Scheme::Type::https },
             std::tuple{ somi::net::Scheme::Type::dicomweb, somi::net::Scheme::Type::http } })
    {
        if (m_calledAddress.scheme().typeof() == std::get<0>(t))
        {
            auto addr = m_calledAddress;
            addr.scheme(std::get<1>(t));
            return addr.toString();
        }
    }
    return m_calledAddress.toString();
}

// stowrs - url
// curl - H "Content-Type: multipart/related; type=\"application/dicom\"" - F "content=@IMAGE2.dcm; type=application/dicom" - X
// POST http ://localhost:23133/api/stow/studies/idgoeshere -i -v
// sending is here
OFCondition scustow::insertStowData(DcmDataset* dataSet)
{
    if (dataSet == nullptr)
        return EC_IllegalParameter;

    OFCondition eRet = EC_Normal;

    CURL* curl = nullptr;
    CURLcode res = CURLE_OK;
    web_upload_context_t uploadCtx;
    uploadCtx.dset = dataSet;
    uploadCtx.xfer = dataSet->getCurrentXfer();
    uploadCtx.owner = this;

    // use default size for upload buffer ( 64KB)
    curl = curl_easy_init();
    if (curl)
    {
        struct curl_slist* curl_slistHeaders = nullptr;
        char cHeader[8192] = { "Content-Type: multipart/related; type=application/dicom; boundary=DCMESSAGEBOUNDARY" };
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);
        m_sResponse.clear();

        if (!m_accessToken.empty())
        {
            sprintf(cHeader, "Authorization: Bearer %s", m_accessToken.c_str());
            curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);
        }

        sprintf(cHeader, "Transfer-Encoding: chunked");
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        std::string sHost = getHttpUrl();

        _somiVLOG_DEBUG("Start upload payload to %s", sHost.c_str());

        int nPort = m_calledAddress.port().tcp_port();
        if (nPort != -1)
        {
            _somiVLOG_DEBUG("Port : %d", nPort);
            curl_easy_setopt(curl, CURLOPT_PORT, nPort);
        }
        curl_easy_setopt(curl, CURLOPT_URL, sHost.c_str());
        checkExpect(curl, curl_slistHeaders);

        bool bVerify = false;
        const char* pPEM = nullptr;

        checkSSL(curl, pPEM, bVerify);
        curl_easy_setopt(curl, CURLOPT_POST, 1);                        // step 1
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curl_slistHeaders);  // step 2, override headers

        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, nullptr);  // enable callbacks
        curl_easy_setopt(curl, CURLOPT_READFUNCTION, CurlRead_CallbackFunc);
        curl_easy_setopt(curl, CURLOPT_READDATA, &uploadCtx);

        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWrite_CallbackFunc_StdString);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &m_sResponse);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, DEF_TIMEOUT_SEC);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

        updateStat(curl);

        // создаём класс работы с файлом без копирования данных
        // TODO: решить вопрос с наполнением MetaInfo
        somi::dicom::DcmFileFormatHolder dff(dataSet);

        dff.transferInit();
        res = curl_easy_perform(curl);
        dff.transferEnd();

        _somiVLOG_DEBUG("Uploaded %" PRIu64 " bytes: header %" PRIu64 ", body %" PRIu64 ", footer %" PRIu64,
            uploadCtx.nHeaderDone + uploadCtx.nBodyDone + uploadCtx.nFooterDone,
            uploadCtx.nHeaderDone,
            uploadCtx.nBodyDone,
            uploadCtx.nFooterDone);

        if (res != CURLE_OK)
        {
            _somiVLOG_ERR("curl_easy_perform() failed: %s", curl_easy_strerror(res));
            m_sResponse = curl_easy_strerror(res);
            eRet = EC_HTTPerror;
        }
        else
        {
            // report stat
            char* rep = nullptr;
            curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &rep);
            if (rep != nullptr)
            {
                _somiVLOG_DEBUG("Used URL : %s", rep);
            }

            uint64_t nBytesUploadDone = m_nBytesSent;
            uint64_t nBytesDownloadDone = m_nBytesReceived;
            updateStat(curl);
            nBytesUploadDone = m_nBytesSent - nBytesUploadDone;
            nBytesDownloadDone = m_nBytesReceived - nBytesDownloadDone;
            _somiVLOG_DEBUG("Bytes sent : %" PRIu64 ", bytes received : %" PRIu64, nBytesUploadDone, nBytesDownloadDone);

            eRet = EC_Normal;
            Json::CharReaderBuilder rbuilder;
            std::unique_ptr<Json::CharReader> const reader(rbuilder.newCharReader());
            Json::Value info;
            std::string errorbuffer;

            _somiVLOG_DEBUG("Response : %s", m_sResponse.c_str());

            if (reader->parse(m_sResponse.c_str(), m_sResponse.c_str() + m_sResponse.length(), &info, &errorbuffer))
            {
                if (info.isMember("error"))
                {
                    _somiVLOG_ERR("FAILED : %s", getErrorInfo(info).c_str());
                }
            }
            else
            {
                if (!checkResponseXML(m_sResponse, true))
                {
                    eRet = EC_Uploaderror;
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
    return eRet;
}

std::string scustow::getErrorInfo(Json::Value& info)
{
    std::string sRet;

    sRet = info["error"]["message"].asString().c_str();
    sRet += " ( code : ";
    sRet += info["error"]["code"].asString().c_str();
    sRet += " )";
    return sRet;
}

bool scustow::checkResponseXML(const std::string& sResponse, bool bFullCheck)
{
    bool bRet = false;

    XmlDocument doc(sResponse.c_str(), sResponse.length());
    if (doc)
    {
        XmlNode root(doc);
        if (root && root.isName("NativeDicomModel"))
        {
            if (!bFullCheck)
            {
                bRet = true;
            }
            else
            {
                XmlNode stnode = root.firstChild();

                while (stnode)
                {
                    if (stnode.isName("DicomAttribute"))
                    {
                        std::string sVal = stnode.getAttribute("tag").c_str();
                        int nTag = std::stoi(sVal);
                        // fprintf(stderr, ">> _%s_ : %d \n", sVal.c_str(), nTag);

                        if (nTag == 81190)  // 00081190
                        {
                            // we got RetrieveURL tag, so everything is OK
                            bRet = true;
                            return bRet;
                        }
                    }
                    stnode = stnode.nextSibling();
                }
            }
        }
    }
    return bRet;
}

OFCondition scustow::echo()
{
    std::string sPayload;
    bool bRet = false;

    CURL* curl = nullptr;
    CURLcode res;

    sPayload = "\r\n--DCMESSAGEBOUNDARY\r\nContent-Type: application/json\r\n\r\n";  // header
    sPayload += "{ }";
    sPayload += "\r\n--DCMESSAGEBOUNDARY--\r\n";  // footer

    curl = curl_easy_init();
    if (curl)
    {
        struct curl_slist* curl_slistHeaders = nullptr;
        char cHeader[8192] = { "Content-Type: multipart/related; type=application/json; boundary=DCMESSAGEBOUNDARY" };
        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);
        m_sResponse.clear();

        if (m_accessToken.empty())
        {
            sprintf(cHeader, "Content-Length: %d", (int) sPayload.size());
        }
        else
        {
            sprintf(cHeader, "Content-Length: %d\r\nAuthorization: Bearer %s", (int) sPayload.size(), m_accessToken.c_str());
        }

        curl_slistHeaders = curl_slist_append(curl_slistHeaders, cHeader);

        int nPort = m_calledAddress.port().tcp_port();
        std::string sHost = getHttpUrl();

        char cURL[8192];
        sprintf(cURL, "%s", sHost.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, cURL);
        if (nPort != -1)
        {
            _somiVLOG_DEBUG("Port : %d", nPort);
            curl_easy_setopt(curl, CURLOPT_PORT, nPort);
        }

        bool bVerify = false;
        const char* pPEM = nullptr;

        checkExpect(curl, curl_slistHeaders);
        checkSSL(curl, pPEM, bVerify);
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
            m_sResponse = curl_easy_strerror(res);
        }
        else
        {
            updateStat(curl);
            bRet = checkResponseXML(m_sResponse, false);
        }
        curl_slist_free_all(curl_slistHeaders);
        curl_easy_cleanup(curl);
    }
    else
    {
        _somiLOG_ERR("curl_easy_init() failed");
    }
    return bRet ? EC_Normal : EC_InternalError;
}

}
}
