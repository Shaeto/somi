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

#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcpath.h>
#include <dcmtk/dcmdata/dcvrda.h>
#include <dcmtk/dcmdata/dcvrtm.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/diutil.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <somi/utils/utils.h>
#include <somi/utils/strutil.h>
#include <somi/dicom/error.h>
#include <somi/dicom/scudcm.h>
#include <somi/dicom/nevtrptlst.h>
#include <somi/net/sock/connector.h>
#include <somi/net/ssl/connection.h>
#include <somi/net/ssl/layer.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <dcmtk/dcmdata/dcsequen.h>
#include <dcmtk/dcmdata/dcstack.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dcmlayer.h>
#include <dcmtk/dcmnet/dicom.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/dcmnet/dul.h>
#include <dcmtk/dcmnet/lst.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofstd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <somi/dataobj.h>
#include <somi/dicom/scu.h>
#include <somi/interface/logger.h>
#include <somi/interface/syntaxes.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/net/layer.h>
#include <somi/net/profile.h>
#include <somi/net/session.h>
#include <somi/net/tcp/connection.h>
#include <somi/utils/list.h>
#include <somi/utils/fmt.h>
#include <algorithm>
#include <functional>
#include <iterator>
#include <list>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class DcmTagKey;

/** Default implementation of MoveSCU callback class. This implementation is
 *  used when no explicit callback is passed by the user, e.g. in the findscu tool.
 */
class SomiDcmMoveSCUDefaultCallback : public SomiDcmMoveSCUCallback, public SomiLogger
{
public:
    /** constructor
     *  @param extractResponsesToFile if true, C-MOVE-RSP datasets will be stored as DICOM files
     *  @param cancelAfterNResponses if non-negative, a C-MOVE-CANCEL will be issued after the
     *    given number of incoming C-MOVE-RSP messages
     */
    SomiDcmMoveSCUDefaultCallback();

    /// destructor
    ~SomiDcmMoveSCUDefaultCallback() override
    {
    }

    /** callback method that is called once for each incoming C-MOVE-RSP message.
     *  @param request DIMSE command of the original C-MOVE request
     *  @param responseCount number of current response
     *  @param rsp DIMSE command of incoming C-MOVE response
     *  @param responseIdentifiers dataset of incoming C-MOVE response
     */
    void callback(T_DIMSE_C_MoveRQ* request, int responseCount, T_DIMSE_C_MoveRSP* rsp) override;

    void callbackSubOp(T_ASC_Network* aNet, T_ASC_Association** subAssoc) override;

private:
};

/* ---------------- class SomiDcmFindSCUCallback ---------------- */

SomiDcmFindSCUCallback::SomiDcmFindSCUCallback() : assoc_(nullptr), presId_(0)
{
}

void SomiDcmFindSCUCallback::setAssociation(T_ASC_Association* assoc)
{
    assoc_ = assoc;
}

void SomiDcmFindSCUCallback::setPresentationContextID(T_ASC_PresentationContextID presId)
{
    presId_ = presId;
}

/* ---------------- class SomiDcmFindSCUDefaultCallback ---------------- */

SomiDcmFindSCUDefaultCallback::SomiDcmFindSCUDefaultCallback(unsigned int cancelAfterNResponses)
: SomiDcmFindSCUCallback()
, cancelAfterNResponses_(cancelAfterNResponses)
{
}

void SomiDcmFindSCUDefaultCallback::callback(
    T_DIMSE_C_FindRQ* request, int responseCount, T_DIMSE_C_FindRSP* rsp, DcmDataset* responseIdentifiers)
{
    /* dump delimiter */
    _somiLOG_INFO("---------------------------");

    if (!request)
    {
        _somiLOG_ERR("Empty pointer to the request");
        return;
    }

    if (!rsp)
    {
        _somiLOG_ERR("Empty pointer to the response");
        return;
    }

    /* dump response number */
    _somiVLOG_WARN("Find Response: %d (%s)", responseCount, DU_cfindStatusString(rsp->DimseStatus));

    if (responseIdentifiers)
    {
        /* dump data set which was received */
        std::stringstream stream;
        stream << DcmObject::PrintHelper(*responseIdentifiers);
        _somiLOG_WARN(stream.str());
    }

    /* should we send a cancel back ?? */
    if (assoc_ != nullptr && (cancelAfterNResponses_ > 0 && static_cast<int>(cancelAfterNResponses_) == responseCount))
    {
        _somiVLOG_INFO("Sending Cancel Request, MsgID: %d, PresID: %d", request->MessageID, presId_);
        OFCondition cond = DIMSE_sendCancelRequest(assoc_, presId_, request->MessageID);
        if (cond.bad())
        {
            std::string temp_str;
            _somiVLOG_ERR("Cancel Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
        }
    }
}

/* ---------------- class SomiDcmMoveSCUCallback ---------------- */

SomiDcmMoveSCUCallback::SomiDcmMoveSCUCallback() : assoc_(nullptr), presId_(0), m_numFailedResponses(0)
{
}

void SomiDcmMoveSCUCallback::setAssociation(T_ASC_Association* assoc)
{
    assoc_ = assoc;
}

void SomiDcmMoveSCUCallback::setPresentationContextID(T_ASC_PresentationContextID presId)
{
    presId_ = presId;
}

int SomiDcmMoveSCUCallback::getNumFailedResponses() const
{
    return m_numFailedResponses;
}

/* ---------------- class SomiDcmMoveSCUDefaultCallback ---------------- */

SomiDcmMoveSCUDefaultCallback::SomiDcmMoveSCUDefaultCallback() : SomiDcmMoveSCUCallback()
{
    m_numFailedResponses = 0;
}

void SomiDcmMoveSCUDefaultCallback::callback(
    [[maybe_unused]] T_DIMSE_C_MoveRQ* request, int responseCount, T_DIMSE_C_MoveRSP* rsp)
{
    if (infoLevelVerbosity())
    {
        /* dump response number */
        std::string temp_str;
        _somiVLOG_INFO("Move Response %d :(%s)\n%s",
            responseCount,
            DU_cfindStatusString(rsp->DimseStatus),
            DIMSE_dumpMessage(temp_str, *rsp, DIMSE_INCOMING).c_str());
    }

    if (rsp->DimseStatus != STATUS_Success && rsp->DimseStatus != STATUS_Pending && !DICOM_WARNING_STATUS(rsp->DimseStatus))
    {
        m_numFailedResponses++;
    }
}

void SomiDcmMoveSCUDefaultCallback::callbackSubOp(
    [[maybe_unused]] T_ASC_Network* aNet, [[maybe_unused]] T_ASC_Association** subAssoc)
{
    _somiLOG_INFO("Move SubOp request");
}

/* ---------------- class SomiDcmGetSCUCallback ---------------- */

SomiDcmGetSCUCallback::SomiDcmGetSCUCallback()
: assoc_(nullptr)
, presId_(0)
, m_numFailedResponses(0)
, m_timeout(30)
, m_cancelled(false)
{
}

void SomiDcmGetSCUCallback::setAssociation(T_ASC_Association* assoc)
{
    assoc_ = assoc;
}

void SomiDcmGetSCUCallback::setPresentationContextID(T_ASC_PresentationContextID presId)
{
    presId_ = presId;
}

void SomiDcmGetSCUCallback::setTimeout(int timeout)
{
    m_timeout = timeout;
}

int SomiDcmGetSCUCallback::getNumFailedResponses() const
{
    return m_numFailedResponses;
}

/* ---------------- class SomiDcmGetSCUCallback ---------------- */

SomiDcmGetSCUDefaultCallback::SomiDcmGetSCUDefaultCallback() : SomiDcmGetSCUCallback()
{
}

void SomiDcmGetSCUDefaultCallback::callbackData([[maybe_unused]] const char* pData, size_t nSize)
{
    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO("callbackData %zu bytes", nSize);
    }
}

void SomiDcmGetSCUDefaultCallback::callback(T_DIMSE_C_GetRQ* request, int responseCount, T_DIMSE_C_GetRSP* rsp)
{
    std::string temp_str;

    if (infoLevelVerbosity())
    {
        /* dump response number */
        _somiVLOG_INFO("Get Response %d :(%s)\n%s",
            responseCount,
            DU_cfindStatusString(rsp->DimseStatus),
            DIMSE_dumpMessage(temp_str, *rsp, DIMSE_INCOMING).c_str());
    }

    if (rsp->DimseStatus != STATUS_Success && rsp->DimseStatus != STATUS_Pending && !DICOM_WARNING_STATUS(rsp->DimseStatus))
    {
        m_numFailedResponses++;
    }

    /* should we send a cancel back ?? */
    if (assoc_ != nullptr && m_cancelled)
    {
        _somiVLOG_WARN("Sending Cancel Request, MsgID: %d, PresID: %d", request->MessageID, presId_);
        OFCondition cond = DIMSE_sendCancelRequest(assoc_, presId_, request->MessageID);
        if (cond.bad())
        {
            _somiVLOG_ERR("Cancel Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
        }
    }
}

void SomiDcmGetSCUDefaultCallback::callbackSubOp(T_ASC_Association* assoc,
    T_ASC_PresentationContextID presID,
    T_DIMSE_C_StoreRQ* request,
    T_DIMSE_BlockingMode blockMode,
    int timeout)
{
    _somiLOG_INFO("Get SubOp request");

    DcmFileFormat fileformat;
    DcmDataset* dset = fileformat.getDataset();

    OFCondition cond = DIMSE_storeProvider(
        assoc, presID, request, reinterpret_cast<char*>(NULL), true, &dset, NULL, NULL, blockMode, timeout);
}

static void findProgressCallback(
    void* callbackData, T_DIMSE_C_FindRQ* request, int responseCount, T_DIMSE_C_FindRSP* rsp, DcmDataset* responseIdentifiers)
{
    SomiDcmFindSCUCallback* callback = OFreinterpret_cast(SomiDcmFindSCUCallback*, callbackData);
    if (callback)
        callback->callback(request, responseCount, rsp, responseIdentifiers);
}

namespace somi
{

namespace dicom
{

static void moveProgressCallback(void* callbackData, T_DIMSE_C_MoveRQ* request, int responseCount, T_DIMSE_C_MoveRSP* response)
{
    SomiDcmMoveSCUCallback* callback = OFreinterpret_cast(SomiDcmMoveSCUCallback*, callbackData);
    if (callback)
        callback->callback(request, responseCount, response);
}

static void moveSubOpCallback(void* subOpCallbackData, T_ASC_Network* aNet, T_ASC_Association** subAssoc)
{
    SomiDcmMoveSCUCallback* callback = OFreinterpret_cast(SomiDcmMoveSCUCallback*, subOpCallbackData);
    if (callback)
        callback->callbackSubOp(aNet, subAssoc);
}

static void getProgressCallback(void* callbackData, T_DIMSE_C_GetRQ* request, int responseCount, T_DIMSE_C_GetRSP* response)
{
    SomiDcmGetSCUCallback* callback = OFreinterpret_cast(SomiDcmGetSCUCallback*, callbackData);
    if (callback)
        callback->callback(request, responseCount, response);
}

static void getSubOpCallback(void* callbackData,
    T_ASC_Association* assoc,
    T_ASC_PresentationContextID presID,
    T_DIMSE_C_StoreRQ* request,
    T_DIMSE_BlockingMode blockMode,
    int timeout)
{
    SomiDcmGetSCUCallback* callback = OFreinterpret_cast(SomiDcmGetSCUCallback*, callbackData);
    if (callback)
        callback->callbackSubOp(assoc, presID, request, blockMode, timeout);
}

static void progressCallback(void* callbackData, T_DIMSE_StoreProgress* progress, T_DIMSE_C_StoreRQ* /*req*/)
{
    scu* context = OFstatic_cast(scu*, callbackData);
    if (context->infoLevelVerbosity())
    {
        switch (progress->state)
        {
            case DIMSE_StoreBegin:
                context->extVLOG(
                    DELL_informational, NULL, 0, "XMIT Started (%lu : %lu)", progress->totalBytes, progress->progressBytes);
                break;
            case DIMSE_StoreEnd:
                context->extVLOG(DELL_informational,
                    NULL,
                    0,
                    "XMIT Finished, %lu of %lu bytes sent",
                    progress->progressBytes,
                    progress->totalBytes);
                break;
            case DIMSE_StoreProgressing:
                [[fallthrough]];
            default:
                //            putchar('.');
                break;
        }
    }
}

scudcm::scudcm(const SomiLogger& logger, scu_context&& ctx)
: scu(logger, std::move(ctx))
, m_bIsAcceptor(false)
, m_net(NULL)
, m_assoc(NULL)
, m_params(NULL)
, m_maxReceivePDULength(ASC_DEFAULTMAXPDU)
, m_context_pid(1)
, m_bCanReleaseAssociation(true)
, m_bHasMoveOriginatorAE(false)
, m_bHasMoveOriginatorID(false)
, m_nMoveOriginatorID(0)
{
}

OFCondition scudcm::open(const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,
    unsigned int connectTimeout,
    unsigned int transferTimeout,
    bool acceptor,
    unsigned int pduSize,
    std::optional<unsigned long> idx_local_device,
    std::optional<unsigned long> idx_remote_device)
{
    somi::net::TLSConnectionProfile profile;

    return open(callingAddress,
        calledAddress,
        profile,
        connectTimeout,
        transferTimeout,
        acceptor,
        pduSize,
        idx_local_device,
        idx_remote_device);
}

OFCondition scudcm::open(const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,
    somi::net::TLSConnectionProfile& profile,
    unsigned int connectTimeout,
    unsigned int transferTimeout,
    bool acceptor,
    unsigned int pduSize,
    std::optional<unsigned long> idx_local_device,
    std::optional<unsigned long> idx_remote_device)
{
    // класс - посредник создания первичного TCP подключения
    somi::net::SocketTCPLazyConnector stc(connectTimeout,
        transferTimeout,
        [&profile, acceptor](const somi::net::Address& /*calling*/,
            const somi::net::Address& called,
            DcmNativeSocketType sock,
            unsigned int transferTimeout_,
            std::unique_ptr<somi::net::Connection>& con) -> OFCondition
        {
            // этап второй, первичное подключение свершилось, время использовать профиль TLS,
            // если он необходим
            if (!called.isSecure())
            {
                // это TCP подключение

                // создаем долгоживущий экземпляр класса сетевого уровня
                std::shared_ptr<somi::net::Layer> layer = std::make_shared<somi::net::Layer>();
                if (layer == nullptr)
                    return EC_MemoryExhausted;
                // запрашиваем экземпляр класса транспортного уровня DCMTK
                std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, false));
                if (tcon == nullptr)
                    return EC_IllegalParameter;
                // преобразуем его в транспортный класс соединения СОМИ
                con = std::make_unique<somi::net::ConnectionTCP>(transferTimeout_, layer, std::move(tcon));
                if (con == nullptr)
                    return EC_MemoryExhausted;
                return EC_Normal;
            }

            // это TLS подключение, создаём класс надлежащего транспортного уровня и
            // заполняем его свойства согласно профиля
            T_ASC_NetworkRole role = acceptor ? NET_ACCEPTORREQUESTOR : NET_REQUESTOR;

            // создаём долгоживущий экземпляр класса сетевого уровня SSL, инициализацию начальных случайных данных оставляем на
            // openssl
            std::shared_ptr<somi::net::LayerSSL> layer = std::make_shared<somi::net::LayerSSL>(role, nullptr, false);
            if (layer == nullptr)
                return EC_MemoryExhausted;

            // настраиваем состояние класса
            OFCondition cond = layer->configure(profile);
            if (cond.bad())
                return cond;

            // запрашиваем у объекта уровня создание экземпляра класса транспортного соединения DCMTK
            std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, true));
            if (tcon == nullptr)
                return EC_IllegalParameter;

            // преобразуем его в экземпляр подключения СОМИ
            con = std::make_unique<somi::net::ConnectionSSL>(transferTimeout_, layer, std::move(tcon));
            if (con == nullptr)
                return EC_MemoryExhausted;

            return EC_Normal;
        });

    // этап первый и второй (смотри выше), запрашиваем подключение
    std::unique_ptr<somi::net::Connection> con;

    OFCondition cond = stc.connect(callingAddress, calledAddress, nullptr, con);
    if (cond.bad())
        return cond;

    return open(std::move(con), callingAddress, calledAddress, acceptor, pduSize, idx_local_device, idx_remote_device);
}

OFCondition scudcm::open(const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,
    std::shared_ptr<somi::net::Layer>& transportLayer,
    unsigned int connectTimeout,
    unsigned int transferTimeout,
    bool acceptor,
    unsigned int pduSize,
    std::optional<unsigned long> idx_local_device,
    std::optional<unsigned long> idx_remote_device)
{
    if (!transportLayer)
        return EC_IllegalParameter;

    // класс - посредник создания первичного TCP подключения
    somi::net::SocketTCPLazyConnector stc(connectTimeout,
        transferTimeout,
        [&transportLayer, acceptor](const somi::net::Address& /*calling*/,
            const somi::net::Address& called,
            DcmNativeSocketType sock,
            unsigned int transferTimeout_,
            std::unique_ptr<somi::net::Connection>& con) -> OFCondition
        {
            (void) acceptor;

            // этап второй, первичное подключение свершилось
            // создаём транспортное подключение с помощью transportLayer
            if (!called.isSecure())
            {
                // это TCP подключение

                // запрашиваем экземпляр класса транспортного уровня DCMTK
                std::unique_ptr<DcmTransportConnection> tcon(transportLayer->createConnection(sock, false));
                if (tcon == nullptr)
                    return EC_IllegalParameter;
                // преобразуем его в транспортный класс соединения СОМИ
                con = std::make_unique<somi::net::ConnectionTCP>(transferTimeout_, transportLayer, std::move(tcon));
                if (con == nullptr)
                    return EC_MemoryExhausted;
                return EC_Normal;
            }

            // запрашиваем у объекта уровня создание экземпляра класса транспортного соединения DCMTK
            std::unique_ptr<DcmTransportConnection> tcon(transportLayer->createConnection(sock, true));
            if (tcon == nullptr)
                return EC_IllegalParameter;

            // преобразуем его в экземпляр подключения СОМИ
            con = std::make_unique<somi::net::ConnectionSSL>(transferTimeout_, transportLayer, std::move(tcon));
            if (con == nullptr)
                return EC_MemoryExhausted;

            return EC_Normal;
        });

    // этап первый и второй (смотри выше), запрашиваем подключение
    std::unique_ptr<somi::net::Connection> con;

    OFCondition cond = stc.connect(callingAddress, calledAddress, nullptr, con);
    if (cond.bad())
        return cond;

    return open(std::move(con), callingAddress, calledAddress, acceptor, pduSize, idx_local_device, idx_remote_device);
}

OFCondition scudcm::open(std::unique_ptr<somi::net::Connection> conn,
    const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,
    bool acceptor,
    unsigned int pduSize,
    std::optional<unsigned long> idx_local_device,
    std::optional<unsigned long> idx_remote_device)
{
    OFCondition cond = scu::init(std::move(conn), callingAddress, calledAddress, idx_local_device, idx_remote_device);
    if (cond.bad())
        return cond;

    m_bIsAcceptor = acceptor;

    if (pduSize)
        m_maxReceivePDULength = pduSize;

    T_ASC_NetworkRole role = acceptor ? NET_ACCEPTORREQUESTOR : NET_REQUESTOR;

    cond = ASC_initializeNetwork(role, nullptr, 0, m_conn.get(), static_cast<int>(m_acse_timeout), &m_net);
    if (cond.good())
    {
        // DCMTK принял на себя обязательства о владении соединением
        (void) m_conn.release();
    }
    else
    {
        std::string temp_str;
        _somiVLOG_ERR("cannot initialize DICOM network %s->%s: %s",
            callingAddress.toString().c_str(),
            calledAddress.toString().c_str(),
            DimseCondition::dump(temp_str, cond).c_str());
        return cond;
    }

    return EC_Normal;
}

OFCondition scudcm::open(T_ASC_Association* assoc, bool acceptor)
{
    m_assoc = assoc;
    m_params = assoc->params;
    m_net = NULL;
    m_bCanReleaseAssociation = OFFalse;
    m_bIsAcceptor = acceptor;

    return EC_Normal;
}

void scudcm::close()
{
    if (m_net)
    {
        bool abortAssoc = true;

        scudcm::releaseAssociation(abortAssoc);

        /* drop the network, i.e. free memory of T_ASC_Network* structure. This call */
        /* is the counterpart of ASC_initializeNetwork(...) which was called above. */
        OFCondition cond = ASC_dropNetwork(&m_net);
        if (cond.bad())
        {
            std::string temp_str;

            _somiVLOG_ERR("Drop Network: %s", DimseCondition::dump(temp_str, cond).c_str());
            //<><------><------>return 1;
        }
    }
    //<>clearTransferSyntaxes();
    m_context_pid = 1;

    scu::close();
}

void scudcm::initFSM()
{
    T_ASC_NetworkRole role = NET_REQUESTOR;
    T_ASC_Network* net = NULL;

    OFCondition cond = ASC_initializeNetwork(role, 0, 1, &net);
    if (cond.good())
    {
        ASC_dropNetwork(&net);
    }
}

OFCondition scudcm::echo()
{
    DIC_US msgId = m_assoc->nextMsgID++;
    DIC_US status;
    DcmDataset* statusDetail = NULL;

    /* dump information if required */
    _somiVLOG_DEBUG("Echo [%d] ", msgId);

    /* send C-ECHO-RQ and handle response */
    OFCondition cond
        = DIMSE_echoUser(m_assoc, msgId, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &status, &statusDetail);

    /* depending on if a response was received, dump some information */
    if (cond.good())
    {
        _somiVLOG_DEBUG("Complete [Status: %s]", DU_cstoreStatusString(status));
    }
    else
    {
        _somiVLOG_WARN("C-Echo Failed: %s", cond.text());
    }

    /* check for status detail information, there should never be any */
    if (statusDetail != NULL)
    {
        std::ostringstream logstr;
        statusDetail->print(logstr);
        _somiVLOG_WARN("C-Echo Status Detail (should never be any): %s", logstr.str().c_str());
        delete statusDetail;
    }

    /* return result value */
    return cond;
}

OFCondition scudcm::findSCU(DcmDataset& dset,
    const std::string& abstractSyntax,
    T_DIMSE_Priority priority,
    unsigned int cancelAfterNResponses,
    std::list<std::string>* overrideKeys,
    SomiDcmFindSCUCallback* callback)
{
    T_ASC_PresentationContextID presId;
    T_DIMSE_C_FindRQ req;
    T_DIMSE_C_FindRSP rsp;
    std::string temp_str;

    /* if there is a valid filename */
    OFCondition cond;

    if (overrideKeys)
    {
        /* replace specific keys by those in overrideKeys */
        auto path = overrideKeys->begin();
        auto endOfList = overrideKeys->end();

        DcmPathProcessor proc;
        /* disable item wildcards since they don't make sense for Q/R or worklist
        where always a single item is sent in the query. Further, do not check
        for private reservations in query dataset.
        */
        proc.setItemWildcardSupport(false);
        proc.checkPrivateReservations(false);
        while (path != endOfList)
        {
            cond = proc.applyPathWithValue(&dset, *path);
            if (cond.bad())
            {
                _somiVLOG_ERR("Bad override key/path: %s: %s", (*path).c_str(), cond.text());
                return cond;
            }
            path++;
        }
    }

    /* figure out which of the accepted presentation contexts should be used */
    presId = ASC_findAcceptedPresentationContextID(m_assoc, abstractSyntax);

    if (presId == 0)
    {
        _somiLOG_ERR("No presentation context");
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;
    }

    /* prepare C-FIND-RQ message */
    memset(reinterpret_cast<char*>(&req), 0, sizeof(req));
    OFStandard::strlcpy(req.AffectedSOPClassUID, abstractSyntax, sizeof(req.AffectedSOPClassUID));
    req.DataSetType = DIMSE_DATASET_PRESENT;
    req.Priority = priority;  // DIMSE_PRIORITY_LOW;

    /* prepare the callback data */
    SomiDcmFindSCUDefaultCallback defaultCallback(cancelAfterNResponses);
    chainLog(&defaultCallback);

    if (callback == NULL)
        callback = &defaultCallback;
    callback->setAssociation(m_assoc);
    callback->setPresentationContextID(presId);

    DcmDataset* statusDetail = NULL;

    /* complete preparation of C-FIND-RQ message */
    req.MessageID = m_assoc->nextMsgID++;

    /* if required, dump some more general information */
    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO("%s", DIMSE_dumpMessage(temp_str, req, DIMSE_OUTGOING, &dset, presId).c_str());
    }

    int responseCount = 0;
    /* finally conduct transmission of data */
    cond = DIMSE_findUser(m_assoc,
        presId,
        &req,
        &dset,
        responseCount,
        findProgressCallback,
        callback,
        DIMSE_NONBLOCKING,
        static_cast<int>(m_acse_timeout),
        &rsp,
        &statusDetail);

    /* dump some more general information */
    if (cond.good())
    {
        if (infoLevelVerbosity())
        {
            _somiVLOG_INFO("%s", DIMSE_dumpMessage(temp_str, rsp, DIMSE_INCOMING).c_str());
        }
        else
        {
            if (rsp.DimseStatus != STATUS_Success)
            {
                _somiVLOG_ERR("Find Response: %s", DU_cfindStatusString(rsp.DimseStatus));
            }
        }
    }
    else
    {
        if (infoLevelVerbosity())
        {
            // query keys already were dumped
            _somiVLOG_ERR("Find Failed, %s", DimseCondition::dump(temp_str, cond).c_str());
        }
        else
        {
            std::stringstream stream;
            stream << DcmObject::PrintHelper(dset, DCMTypes::PF_shortenLongTagValues);
            _somiVLOG_ERR("Find Failed, query keys: %s", stream.str().c_str());

            _somiVLOG_ERR("%s", DimseCondition::dump(temp_str, cond).c_str());
        }
    }

    /* dump status detail information if there is some */
    if (statusDetail != NULL && warningLevelVerbosity())
    {
        std::stringstream stream;
        stream << DcmObject::PrintHelper(*statusDetail, DCMTypes::PF_shortenLongTagValues);
        _somiVLOG_ERR("Status Detail: %s", stream.str().c_str());
        delete statusDetail;
    }

    /* return */
    return cond;
}

OFCondition scudcm::moveSCU(DIC_US moveMsgID,
    DcmDataset& query,
    const std::string& abstractSyntax,
    T_DIMSE_Priority priority,
    const std::string& moveDestination,
    SomiDcmMoveSCUCallback* callback)
{
    T_ASC_PresentationContextID presId = 0;
    T_DIMSE_C_MoveRQ req;
    T_DIMSE_C_MoveRSP rsp;
    DIC_US msgId = moveMsgID;  // m_assoc->nextMsgID++;
    DcmDataset* rspIds = NULL;
    DcmDataset* statusDetail = NULL;
    std::string temp_str;

    SomiDcmMoveSCUDefaultCallback defaultCallback;
    chainLog(&defaultCallback);

    if (callback == NULL)
        callback = &defaultCallback;
    callback->setAssociation(m_assoc);
    callback->setPresentationContextID(presId);

    req.MessageID = msgId;
    OFStandard::strlcpy(req.AffectedSOPClassUID, abstractSyntax, sizeof(req.AffectedSOPClassUID));
    req.Priority = priority;
    req.DataSetType = DIMSE_DATASET_PRESENT;
    if (moveDestination.empty())
    {
        /* set the destination to be me */
        OFStandard::strlcpy(req.MoveDestination, m_callingAddress.aetitle(), sizeof(req.MoveDestination));
    }
    else
    {
        OFStandard::strlcpy(req.MoveDestination, moveDestination, sizeof(req.MoveDestination));
    }

    presId = ASC_findAcceptedPresentationContextID(m_assoc, abstractSyntax);
    if (presId == 0)
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;

    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO("Sending Move Request: MsgID %d", msgId);

        _somiLOG_INFO(DIMSE_dumpMessage(temp_str, req, DIMSE_OUTGOING, &query).c_str());
    }

    OFCondition cond = DIMSE_moveUser(m_assoc,
        presId,
        &req,
        &query,
        moveProgressCallback,
        callback,
        DIMSE_NONBLOCKING,
        static_cast<int>(m_acse_timeout),
        m_net,
        moveSubOpCallback,
        callback,
        &rsp,
        &statusDetail,
        &rspIds);

    if (cond == EC_Normal)
    {
        /* dump some more general information */
        if (infoLevelVerbosity())
        {
            _somiLOG_INFO(DIMSE_dumpMessage(temp_str, rsp, DIMSE_INCOMING).c_str());
            if (rspIds != NULL)
            {
                std::stringstream stream;
                stream << DcmObject::PrintHelper(*rspIds, DCMTypes::PF_shortenLongTagValues);
                _somiVLOG_INFO("Response Identifiers:\n%s", stream.str().c_str());
            }
        }
        if (rsp.DimseStatus == STATUS_Success)
        {
        }
        else if (DICOM_WARNING_STATUS(rsp.DimseStatus))
        {
            _somiVLOG_WARN("Move SCU: Move Warning: Response Status: %s", DU_cmoveStatusString(rsp.DimseStatus));
        }
        else
        {
            std::string tmp_str;
            somi::strutil::format(
                tmp_str, 1024, "Move SCU: Move Failed: Response Status: %s", DU_cmoveStatusString(rsp.DimseStatus));
            _somiLOG_ERR(tmp_str);
            cond = makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, tmp_str.c_str());
        }
    }
    else
    {
        _somiVLOG_ERR("Move Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
    }

    if (statusDetail != NULL && warningLevelVerbosity())
    {
        std::stringstream stream;
        stream << DcmObject::PrintHelper(*statusDetail, DCMTypes::PF_shortenLongTagValues);
        _somiVLOG_WARN("Status Detail:\n%s", stream.str().c_str());
        delete statusDetail;
    }

    if (callback->getNumFailedResponses())
    {
        _somiVLOG_WARN("C-Move finished, received %d responses with error in status", callback->getNumFailedResponses());
    }

    if (rspIds != NULL)
        delete rspIds;

    return cond;
}

OFCondition scudcm::getSCU(
    DcmDataset& query, const std::string& abstractSyntax, T_DIMSE_Priority priority, SomiDcmGetSCUCallback* callback)
{
    T_ASC_PresentationContextID presId;
    T_DIMSE_C_GetRQ req;
    T_DIMSE_C_GetRSP rsp;
    DIC_US msgId = m_assoc->nextMsgID++;
    DcmDataset* rspIds = NULL;
    DcmDataset* statusDetail = NULL;
    std::string temp_str;

    SomiDcmGetSCUDefaultCallback defaultCallback;
    chainLog(&defaultCallback);

    if (callback == NULL)
        callback = &defaultCallback;
    callback->setAssociation(m_assoc);
    callback->setTimeout(static_cast<int>(m_acse_timeout));

    req.MessageID = msgId;
    OFStandard::strlcpy(req.AffectedSOPClassUID, abstractSyntax, sizeof(req.AffectedSOPClassUID));
    req.Priority = priority;
    req.DataSetType = DIMSE_DATASET_PRESENT;

    presId = ASC_findAcceptedPresentationContextID(m_assoc, abstractSyntax);
    if (presId == 0)
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;

    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO("Sending C-GET Request: MsgID %d", msgId);

        _somiLOG_INFO(DIMSE_dumpMessage(temp_str, req, DIMSE_OUTGOING, &query).c_str());
    }

    OFCondition cond = DIMSE_getUser(m_assoc,
        presId,
        &req,
        &query,
        getProgressCallback,
        callback,
        DIMSE_NONBLOCKING,
        static_cast<int>(m_acse_timeout),
        m_net,
        getSubOpCallback,
        callback,
        &rsp,
        &statusDetail,
        &rspIds);

    if (cond == EC_Normal)
    {
        if (infoLevelVerbosity())
        {
            _somiLOG_INFO(DIMSE_dumpMessage(temp_str, rsp, DIMSE_INCOMING).c_str());
            if (rspIds != NULL)
            {
                std::stringstream stream;
                stream << DcmObject::PrintHelper(*rspIds, DCMTypes::PF_shortenLongTagValues);
                _somiVLOG_INFO("Response Identifiers:\n%s", stream.str().c_str());
            }
        }
    }
    else
    {
        _somiVLOG_ERR("C-GET Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
    }

    if (statusDetail != NULL && warningLevelVerbosity())
    {
        std::stringstream stream;
        stream << DcmObject::PrintHelper(*statusDetail, DCMTypes::PF_shortenLongTagValues);
        _somiVLOG_WARN("Status Detail:\n%s", stream.str().c_str());
        delete statusDetail;
    }

    if (callback->getNumFailedResponses())
    {
        _somiVLOG_WARN("C-GET finished, received %d responses with error in status", callback->getNumFailedResponses());
    }

    if (rspIds != NULL)
        delete rspIds;

    return cond;
}

OFCondition scudcm::moveStudy(
    const std::string& StudyInstanceUID, const std::string& moveDestAE, SomiDcmMoveSCUCallback* callback)
{
    DcmDataset query;
    query.putAndInsertString(DCM_QueryRetrieveLevel, "STUDY");
    query.putAndInsertOFStringArray(DCM_StudyInstanceUID, StudyInstanceUID);

    return moveSCU(m_assoc->nextMsgID++,
        query,
        UID_MOVEStudyRootQueryRetrieveInformationModel,
        DIMSE_PRIORITY_MEDIUM,
        moveDestAE,
        callback);
}

OFCondition scudcm::movePatient(const std::string& patientID, const std::string& moveDestAE, SomiDcmMoveSCUCallback* callback)
{
    DcmDataset query;
    query.putAndInsertString(DCM_QueryRetrieveLevel, "PATIENT");
    query.putAndInsertOFStringArray(DCM_PatientID, patientID);

    return moveSCU(m_assoc->nextMsgID++,
        query,
        UID_MOVEPatientRootQueryRetrieveInformationModel,
        DIMSE_PRIORITY_MEDIUM,
        moveDestAE,
        callback);
}

OFCondition scudcm::getStudy(const std::string& StudyInstanceUID, SomiDcmGetSCUCallback* callback)
{
    DcmDataset query;
    query.putAndInsertString(DCM_QueryRetrieveLevel, "STUDY");
    query.putAndInsertOFStringArray(DCM_StudyInstanceUID, StudyInstanceUID);

    return getSCU(query, UID_GETStudyRootQueryRetrieveInformationModel, DIMSE_PRIORITY_MEDIUM, callback);
}

OFCondition scudcm::commitSCU(bool asyncMode,
    DcmDataset* rqDataset,
    std::function<void(const T_DIMSE_N_ActionRSP& response, DcmDataset* rspDataset, DcmDataset* statusDetail)>
        nactionRSPHandler,
    std::function<void(const T_DIMSE_N_EventReportRQ& request, DcmDataset* rqDataset, DcmDataset* statusDetail)>
        nreportRQHandler)
{
    T_ASC_PresentationContextID presId;

    // Determine SOP Class from presentation context
    presId = findAcceptedPresentationContextID(
        UID_StorageCommitmentPushModelSOPClass /*, UID_LittleEndianImplicitTransferSyntax*/);
    if (!presId)
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;

    T_DIMSE_Message request, response;
    T_DIMSE_N_ActionRQ& actionReq = request.msg.NActionRQ;

    DcmDataset* rspDataset = NULL;
    DcmDataset* statusDetail = NULL;

    request.CommandField = DIMSE_N_ACTION_RQ;
    actionReq.MessageID = m_assoc->nextMsgID++;
    actionReq.DataSetType = rqDataset ? DIMSE_DATASET_PRESENT : DIMSE_DATASET_NULL;
    actionReq.ActionTypeID = 1;

    OFStandard::strlcpy(
        actionReq.RequestedSOPClassUID, UID_StorageCommitmentPushModelSOPClass, sizeof(actionReq.RequestedSOPClassUID));
    OFStandard::strlcpy(actionReq.RequestedSOPInstanceUID,
        UID_StorageCommitmentPushModelSOPInstance,
        sizeof(actionReq.RequestedSOPInstanceUID));

    dumpNMessage(request, rqDataset, true);

    // send N-ACTION-RQ
    OFCondition cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presId, &request, NULL, rqDataset, NULL, NULL);
    if (cond.bad())
        return cond;

    T_ASC_PresentationContextID thisPresId;
    T_DIMSE_Message eventReportRsp;
    DIC_US eventReportStatus;

    thisPresId = presId;

    // receive N-ACTION-RSP
    cond = DIMSE_receiveCommand(
        m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &thisPresId, &response, &statusDetail);

    if (cond.bad())
    {
        if (statusDetail)
            delete statusDetail;
        return cond;
    }

    if (response.CommandField != DIMSE_N_ACTION_RSP)
    {
        char buf1[256];
        sprintf(buf1, "DIMSE: Unexpected Response Command Field: 0x%x", static_cast<unsigned>(response.CommandField));
        if (statusDetail)
            delete statusDetail;
        return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);
    }

    if (response.msg.NActionRSP.MessageIDBeingRespondedTo != request.msg.NActionRQ.MessageID)
    {
        char buf1[256];
        sprintf(buf1,
            "DIMSE: Unexpected Response Message ID: 0x%x",
            static_cast<unsigned>(response.msg.NActionRSP.MessageIDBeingRespondedTo));
        if (statusDetail)
            delete statusDetail;
        return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);
    }

    if (response.msg.NActionRSP.DataSetType == DIMSE_DATASET_PRESENT)
    {
        cond = DIMSE_receiveDataSetInMemory(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &thisPresId, &rspDataset, NULL, NULL);

        if (cond.bad())
        {
            if (statusDetail)
                delete statusDetail;
            return cond;
        }
    }

    dumpNMessage(response, rspDataset, false);

    nactionRSPHandler(response.msg.NActionRSP, rspDataset, statusDetail);

    if (rspDataset)
    {
        delete rspDataset;
        rspDataset = NULL;
    }

    if (statusDetail)
    {
        Uint16 Status;

        cond = statusDetail->findAndGetUint16(DCM_Status, Status);
        if (cond.bad())
        {
            delete statusDetail;

            char buf1[256];
            sprintf(buf1, "Failed to get Status (0000, 0900) field from Commitment N-ACTION-RSP");
            return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);
        }

        if (Status != 0)
        {
            std::string errorComment;

            statusDetail->findAndGetOFString(DCM_ErrorComment, errorComment);

            std::string commitResponseError
                = "Storage Commitment request failed with status: 0x" + short2hex(Status) + "\nError msg:\n" + errorComment;

            if (!DICOM_WARNING_STATUS(Status))
            {
                delete statusDetail;
                return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, commitResponseError.c_str());
            }
        }
        delete statusDetail;
        statusDetail = NULL;
    }

    if (asyncMode)
        return EC_Normal;

    // process N-EVENT-REPORT-RQ if available
    do
    {
        thisPresId = presId;
        statusDetail = NULL;
        cond = DIMSE_receiveCommand(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &thisPresId, &response, &statusDetail);

        // return EC_Normal here for async commitment ?
        if (cond.bad())
        {
            if (statusDetail)
                delete statusDetail;
            if (cond == DIMSE_NODATAAVAILABLE || cond == DUL_PEERABORTEDASSOCIATION || cond == DIMSE_RECEIVEFAILED
                || cond == DUL_PEERREQUESTEDRELEASE)
            {
                // suggest to put this commitment transaction to waiting queue
                return EC_WaitingForCommitmentData;
            }
            return cond;
        }

        if (response.CommandField != DIMSE_N_EVENT_REPORT_RQ)
        {
            if (statusDetail)
                delete statusDetail;
            char buf1[256];
            sprintf(buf1, "DIMSE: Unexpected Response Command Field: 0x%x", static_cast<unsigned>(response.CommandField));
            return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);
        }

        rspDataset = NULL;
        if (response.msg.NEventReportRQ.DataSetType == DIMSE_DATASET_PRESENT)
        {
            cond = DIMSE_receiveDataSetInMemory(
                m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &thisPresId, &rspDataset, NULL, NULL);
            if (cond.bad())
            {
                if (statusDetail)
                    delete statusDetail;
                return cond;
            }
        }

        dumpNMessage(response, rspDataset, false);

        nreportRQHandler(response.msg.NEventReportRQ, rspDataset, statusDetail);

        if (rspDataset)
        {
            delete rspDataset;
            rspDataset = NULL;
        }

        if (statusDetail)
        {
            Uint16 Status;

            cond = statusDetail->findAndGetUint16(DCM_Status, Status);
            if (cond.bad())
            {
                delete statusDetail;

                char buf1[256];
                sprintf(buf1, "Failed to get Status (0000, 0900) field from Commitment N-EVENT-REPORT-RQ");
                return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);
            }

            if (Status != 0)
            {
                std::string errorComment;

                statusDetail->findAndGetOFString(DCM_ErrorComment, errorComment);

                std::string commitResponseError = "Storage Commitment response N-EVENT-REPORT-RQ failed with status: 0x"
                    + short2hex(Status) + "\nError msg:\n" + errorComment;

                if (!DICOM_WARNING_STATUS(Status))
                {
                    delete statusDetail;
                    return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, commitResponseError.c_str());
                }
            }
            delete statusDetail;
            statusDetail = NULL;
        }

        // call event handler if registered
        eventReportStatus = STATUS_Success;

        // send back N-EVENT-REPORT-RSP */
        eventReportRsp.CommandField = DIMSE_N_EVENT_REPORT_RSP;
        eventReportRsp.msg.NEventReportRSP.MessageIDBeingRespondedTo = response.msg.NEventReportRQ.MessageID;
        eventReportRsp.msg.NEventReportRSP.EventTypeID = response.msg.NEventReportRQ.EventTypeID;
        eventReportRsp.msg.NEventReportRSP.DimseStatus = eventReportStatus;
        eventReportRsp.msg.NEventReportRSP.DataSetType = DIMSE_DATASET_NULL;
        eventReportRsp.msg.NEventReportRSP.opts = O_NEVENTREPORT_EVENTTYPEID;
        eventReportRsp.msg.NEventReportRSP.AffectedSOPClassUID[0] = 0;
        eventReportRsp.msg.NEventReportRSP.AffectedSOPInstanceUID[0] = 0;
        //		OFStandard::strlcpy(eventReportRsp.msg.NEventReportRSP.AffectedSOPClassUID,
        // UID_StorageCommitmentPushModelSOPClass, sizeof(eventReportRsp.msg.NEventReportRSP.AffectedSOPClassUID));
        //		OFStandard::strlcpy(eventReportRsp.msg.NEventReportRSP.AffectedSOPInstanceUID,
        // UID_StorageCommitmentPushModelSOPInstance, sizeof(eventReportRsp.msg.NEventReportRSP.AffectedSOPInstanceUID));
        dumpNMessage(eventReportRsp, NULL, true);
        cond = DIMSE_sendMessageUsingMemoryData(m_assoc, thisPresId, &eventReportRsp, NULL, NULL, NULL, NULL);

        if (cond.bad())
        {
            return cond;
        }
        break;
    } while (response.CommandField == DIMSE_N_EVENT_REPORT_RQ);

    return EC_Normal;
}

OFCondition scudcm::commitSCU(
    bool asyncMode, const std::string& transUID, somi::list& objs, somi::list& successed, somi::list& failed)
{
    T_ASC_PresentationContextID pcId;

    // Determine SOP Class from presentation context
    pcId = findAcceptedPresentationContextID(
        UID_StorageCommitmentPushModelSOPClass /*, UID_LittleEndianImplicitTransferSyntax*/);
    if (!pcId)
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;

    DcmDataset rqDataset, *rspDataset = NULL;

    std::string objSOPClassUID, objInstanceUID;
    objs.Start();
    while (objs.Next(objInstanceUID, objSOPClassUID))
    {
        DcmItem* item = NULL;
        /* create a new item (and a sequence if required) */
        OFCondition result = rqDataset.findOrCreateSequenceItem(DCM_ReferencedSOPSequence, item, -2 /*append new*/);
        if (result.good())
        {
            /* store the instance level attributes */
            item->putAndInsertOFStringArray(DCM_ReferencedSOPClassUID, objSOPClassUID);
            item->putAndInsertOFStringArray(DCM_ReferencedSOPInstanceUID, objInstanceUID);
        }
    }
    rqDataset.putAndInsertOFStringArray(DCM_TransactionUID, transUID);

    OFCondition cond = commitSCU(
        asyncMode,
        &rqDataset,
        [](const T_DIMSE_N_ActionRSP& /*rsp*/, const DcmDataset* /*dset*/, const DcmDataset* /*statusDetail*/)
        {
        },
        [&rspDataset](const T_DIMSE_N_EventReportRQ& /*rq*/, const DcmDataset* dset, const DcmDataset* /*statusDetail*/)
        {
            if (dset)
            {
                if (rspDataset)
                    delete rspDataset;

                rspDataset = new DcmDataset(*dset);
            }
        });

    if (cond.good())
    {
        if (rspDataset)
        {
            std::string TransactionUID;
            rspDataset->findAndGetOFString(DCM_TransactionUID, TransactionUID);

            if (TransactionUID != transUID)
            {
                delete rspDataset;

                std::string commitResponseError = "Commitment response Transaction UID does not matching to original UID "
                    + TransactionUID + " <> " + transUID;
                return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, commitResponseError.c_str());
            }
            DcmSequenceOfItems* failedSOPSequence = NULL;
            OFCondition result = EC_IllegalCall;

            result = rspDataset->findAndGetSequence(DCM_FailedSOPSequence, failedSOPSequence);
            if (failedSOPSequence != NULL)
            {
                DcmStack stack;
                bool first = true;
                /* iterate over all sequence items */
                while (result.good() && failedSOPSequence->nextObject(stack, first /*intoSub*/).good())
                {
                    DcmItem* ditem = OFstatic_cast(DcmItem*, stack.top());
                    if (ditem != NULL)
                    {
                        std::string ReferencedSOPInstanceUID;
                        Uint16 FailureReason = 0x112;  // by default = no such object

                        ditem->findAndGetOFString(DCM_ReferencedSOPInstanceUID, ReferencedSOPInstanceUID);
                        if (ditem->findAndGetUint16(DCM_FailureReason, FailureReason).bad() || FailureReason == 0)
                        {
                            FailureReason = 0x112;
                        }

                        if (ReferencedSOPInstanceUID.length())
                        {
                            failed.Add(ReferencedSOPInstanceUID, FailureReason, true);
                        }
                    }
                }
            }
            DcmSequenceOfItems* referencedSOPSequence = NULL;

            result = rspDataset->findAndGetSequence(DCM_ReferencedSOPSequence, referencedSOPSequence);
            if (referencedSOPSequence != NULL)
            {
                DcmStack stack;
                bool first = true;
                /* iterate over all sequence items */
                while (result.good() && referencedSOPSequence->nextObject(stack, first /*intoSub*/).good())
                {
                    DcmItem* ditem = OFstatic_cast(DcmItem*, stack.top());
                    if (ditem != NULL)
                    {
                        std::string ReferencedSOPInstanceUID, ReferencedSOPClassUID;

                        ditem->findAndGetOFString(DCM_ReferencedSOPInstanceUID, ReferencedSOPInstanceUID);
                        ditem->findAndGetOFString(DCM_ReferencedSOPClassUID, ReferencedSOPClassUID);

                        if (ReferencedSOPInstanceUID.length())
                        {
                            successed.Add(ReferencedSOPInstanceUID, "0", true);
                        }
                    }
                }
            }
        }
    }
    if (rspDataset)
        delete rspDataset;

    return cond;
}

// Sends N-ACTION request to another DICOM application
// const T_ASC_PresentationContextID presID ?
OFCondition scudcm::nactionSCU(const std::string& SOPClassUID,
    const std::string& SOPInstanceUID,
    DIC_US actionTypeID,
    DcmDataset* reqDataset,
    DIC_US& DimseStatus)
{
    if (SOPInstanceUID.empty() || (reqDataset == NULL))
        return DIMSE_NULLKEY;

    T_ASC_PresentationContextID presID;

    // Determine SOP Class from presentation context
    presID = findAcceptedPresentationContextID(SOPClassUID);
    if (!presID)
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;

    // Prepare DIMSE data structures for issuing request
    OFCondition cond;
    std::string tempStr;
    T_DIMSE_Message request;
    // Make sure everything is zeroed (especially options)
    memset(reinterpret_cast<char*>(&request), 0, sizeof(request));
    T_DIMSE_N_ActionRQ& actionReq = request.msg.NActionRQ;

    request.CommandField = DIMSE_N_ACTION_RQ;
    actionReq.MessageID = m_assoc->nextMsgID++;
    actionReq.DataSetType = DIMSE_DATASET_PRESENT;
    actionReq.ActionTypeID = actionTypeID;

    OFStandard::strlcpy(actionReq.RequestedSOPClassUID, SOPClassUID, sizeof(actionReq.RequestedSOPClassUID));
    OFStandard::strlcpy(actionReq.RequestedSOPInstanceUID, SOPInstanceUID, sizeof(actionReq.RequestedSOPInstanceUID));

    // Send request
    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO("Send N-ACTION Request (MsgID %d)", actionReq.MessageID);
    }
    else if (debugLevelVerbosity())
    {
        _somiVLOG_DEBUG(
            "Send N-ACTION Request:\n%s", DIMSE_dumpMessage(tempStr, request, DIMSE_OUTGOING, reqDataset, presID).c_str());
    }

    cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presID, &request, NULL, reqDataset, NULL, NULL);
    if (cond.bad())
    {
        _somiVLOG_ERR("Failed sending N-ACTION request: %s", DimseCondition::dump(tempStr, cond).c_str());
        return cond;
    }

    // Receive response
    T_DIMSE_Message response;
    memset(reinterpret_cast<char*>(&response), 0, sizeof(response));

    DcmDataset* statusDetail = NULL;

    /* receive response */
    cond
        = DIMSE_receiveCommand(m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &presID, &response, &statusDetail);

    if (cond.bad())
    {
        _somiVLOG_ERR("Failed receiving DIMSE response: %s", DimseCondition::dump(tempStr, cond).c_str());
        if (statusDetail != NULL)
            delete statusDetail;
        return cond;
    }

    // Check command set
    if (response.CommandField == DIMSE_N_ACTION_RSP)
    {
        if (debugLevelVerbosity())
        {
            _somiVLOG_DEBUG(
                "Received N-ACTION Response\n%s", DIMSE_dumpMessage(tempStr, response, DIMSE_INCOMING, NULL, presID).c_str());
        }
        else
        {
            _somiVLOG_INFO("Received N-ACTION Response (%s)", DU_nactionStatusString(response.msg.NActionRSP.DimseStatus));
        }
    }
    else
    {
        _somiVLOG_ERR("Expected N-ACTION response but received DIMSE command 0x%04x\n%s",
            OFstatic_cast(unsigned int, response.CommandField),
            DIMSE_dumpMessage(tempStr, response, DIMSE_INCOMING, NULL, presID).c_str());

        if (statusDetail != NULL)
            delete statusDetail;
        return DIMSE_BADCOMMANDTYPE;
    }
    if (statusDetail != NULL)
    {
        std::ostringstream logstr;
        statusDetail->print(logstr);
        _somiVLOG_WARN("Response has status detail: %s", logstr.str().c_str());
        delete statusDetail;
        statusDetail = NULL;
    }

    // Set return value
    T_DIMSE_N_ActionRSP& actionRsp = response.msg.NActionRSP;
    DimseStatus = actionRsp.DimseStatus;

    // Check whether there is a dataset to be received
    if (actionRsp.DataSetType == DIMSE_DATASET_PRESENT)
    {
        // this should never happen
        DcmDataset* tempDataset = NULL;
        T_ASC_PresentationContextID tempID;
        _somiLOG_WARN("Trying to retrieve unexpected dataset in N-ACTION response");

        cond = DIMSE_receiveDataSetInMemory(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &tempID, &tempDataset, NULL, NULL);
        if (cond.good())
        {
            _somiLOG_WARN("Received unexpected dataset after N-ACTION response, ignoring");
            if (tempDataset)
                delete tempDataset;
        }
        else
        {
            if (tempDataset)
                delete tempDataset;
            return DIMSE_BADDATA;
        }
    }
    if (actionRsp.MessageIDBeingRespondedTo != actionReq.MessageID)
    {
        // since we only support synchronous communication, the message ID in the response
        // should be identical to the one in the request
        _somiVLOG_ERR("Received response with wrong message ID (%d instead of %d)",
            actionRsp.MessageIDBeingRespondedTo,
            actionReq.MessageID);
        return DIMSE_BADMESSAGE;
    }

    return cond;
}

OFCondition scudcm::nreportSCU(const std::string& SOPClassUID,
    const std::string& SOPInstanceUID,
    DIC_US EventTypeID,
    DcmDataset* rqDataset,
    DIC_US& DimseStatus)
{
    T_ASC_PresentationContextID presID;

    // Determine SOP Class from presentation context
    presID = findAcceptedPresentationContextID(SOPClassUID);
    if (!presID)
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;

    std::string temp_str;
    T_DIMSE_Message eventRQ, eventRSP;

    eventRQ.CommandField = DIMSE_N_EVENT_REPORT_RQ;
    OFStandard::strlcpy(
        eventRQ.msg.NEventReportRQ.AffectedSOPClassUID, SOPClassUID, sizeof(eventRQ.msg.NEventReportRQ.AffectedSOPClassUID));
    OFStandard::strlcpy(eventRQ.msg.NEventReportRQ.AffectedSOPInstanceUID,
        SOPInstanceUID,
        sizeof(eventRQ.msg.NEventReportRQ.AffectedSOPInstanceUID));

    eventRQ.msg.NEventReportRQ.DataSetType = rqDataset ? DIMSE_DATASET_PRESENT : DIMSE_DATASET_NULL;
    eventRQ.msg.NEventReportRQ.EventTypeID = EventTypeID;
    eventRQ.msg.NEventReportRQ.MessageID = m_assoc->nextMsgID++;

    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO("Send N-Event-Report Request:\n%s",
            DIMSE_dumpMessage(temp_str, eventRQ.msg.NEventReportRQ, DIMSE_OUTGOING, rqDataset, 0).c_str());
    }

    OFCondition cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presID, &eventRQ, NULL, rqDataset, NULL, NULL);
    if (cond.bad())
    {
        _somiVLOG_ERR("N-Event-Report failed to send request, %s", cond.text());
    }
    else
    {
        DcmDataset* statusDetail = NULL;

        /* receive response */
        cond = DIMSE_receiveCommand(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &presID, &eventRSP, &statusDetail);

        /* check for status detail information, there should never be any */
        if (statusDetail != NULL)
        {
            std::ostringstream logstr;
            statusDetail->print(logstr);
            _somiVLOG_WARN("N-Report-RQ Status Detail (should never be any): %s", logstr.str().c_str());
            delete statusDetail;
        }

        if (cond.bad())
        {
            _somiVLOG_ERR("N-Event-Report failed to receive response, %s", cond.text());
        }
        else
        {
            if (infoLevelVerbosity())
            {
                _somiVLOG_INFO("Received N-Event-Report Response:\n%s",
                    DIMSE_dumpMessage(temp_str, eventRSP.msg.NEventReportRSP, DIMSE_INCOMING, NULL, presID).c_str());
            }

            if (eventRSP.CommandField != DIMSE_N_EVENT_REPORT_RSP)
            {
                char buf1[256];
                sprintf(buf1, "Unexpected Response Command Field: 0x%x", static_cast<unsigned>(eventRSP.CommandField));
                cond = makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);

                _somiVLOG_ERR("N-Event-Report response: %s", cond.text());
            }
            else
            {
                DimseStatus = eventRSP.msg.NEventReportRSP.DimseStatus;

                if (eventRSP.msg.NEventReportRSP.MessageIDBeingRespondedTo != eventRQ.msg.NEventReportRQ.MessageID)
                {
                    char buf1[256];
                    sprintf(buf1,
                        "Unexpected Response MsgId: %d (expected: %d)",
                        eventRSP.msg.CEchoRSP.MessageIDBeingRespondedTo,
                        eventRQ.msg.NEventReportRQ.MessageID);
                    cond = makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);

                    _somiVLOG_ERR("N-Event-Report response: %s", cond.text());
                }
            }
        }
    }
    return cond;
}

//////////////////////////////////////////////////////////////////////////
/* ---------------- class scudcm ---------------- */
scudcm::~scudcm(void)
{
    scudcm::close();
}

OFCondition scudcm::createUPS(std::string& uid, DcmDataset& workitem)
{
    OFCondition cond = EC_Normal;

    /* figure out which of the accepted presentation contexts should be used */
    T_ASC_PresentationContextID presId = ASC_findAcceptedPresentationContextID(m_assoc, UID_UnifiedProcedureStepPushSOPClass);

    if (presId == 0)
    {
        _somiVLOG_ERR("No presentation context for class %s", UID_UnifiedProcedureStepPushSOPClass);
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;
    }

    T_DIMSE_Message request;
    T_DIMSE_Message response;

    DcmDataset* statusDetail = NULL;
    DcmDataset* rspDataset = NULL;

    // construct N-CREATE-RQ
    request.CommandField = DIMSE_N_CREATE_RQ;
    OFStandard::strlcpy(request.msg.NCreateRQ.AffectedSOPClassUID,
        UID_UnifiedProcedureStepPushSOPClass,
        sizeof(request.msg.NCreateRQ.AffectedSOPClassUID));
    request.msg.NCreateRQ.opts = 0;

    if (uid.length())
    {
        OFStandard::strlcpy(
            request.msg.NCreateRQ.AffectedSOPInstanceUID, uid, sizeof(request.msg.NCreateRQ.AffectedSOPInstanceUID));
        request.msg.NCreateRQ.opts |= O_NCREATE_AFFECTEDSOPINSTANCEUID;
    }

    if (EC_Normal == cond)
    {
        cond = sendNRequest(presId, request, &workitem, response, statusDetail, rspDataset);

        if (cond.good())
        {
            if (response.msg.NCreateRSP.opts & O_NCREATE_AFFECTEDSOPINSTANCEUID)
            {
                uid = response.msg.NCreateRSP.AffectedSOPInstanceUID;
            }
        }
    }

    if (statusDetail)
        delete statusDetail;
    if (rspDataset)
        delete rspDataset;

    return cond;
}

OFCondition scudcm::updateUPS(const std::string& uid, DcmDataset& items)
{
    OFCondition cond = EC_Normal;

    /* figure out which of the accepted presentation contexts should be used */
    T_ASC_PresentationContextID presId = ASC_findAcceptedPresentationContextID(m_assoc, UID_UnifiedProcedureStepPushSOPClass);

    if (presId == 0)
    {
        _somiVLOG_ERR("No presentation context for class %s", UID_UnifiedProcedureStepPushSOPClass);
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;
    }

    T_DIMSE_Message request;
    T_DIMSE_Message response;

    DcmDataset* statusDetail = NULL;
    DcmDataset* rspDataset = NULL;

    // construct N-SET-RQ
    request.CommandField = DIMSE_N_SET_RQ;
    OFStandard::strlcpy(request.msg.NSetRQ.RequestedSOPClassUID,
        UID_UnifiedProcedureStepPushSOPClass,
        sizeof(request.msg.NSetRQ.RequestedSOPClassUID));
    OFStandard::strlcpy(request.msg.NSetRQ.RequestedSOPInstanceUID, uid, sizeof(request.msg.NSetRQ.RequestedSOPInstanceUID));

    if (EC_Normal == cond)
    {
        cond = sendNRequest(presId, request, &items, response, statusDetail, rspDataset);
    }

    if (statusDetail)
        delete statusDetail;
    if (rspDataset)
        delete rspDataset;

    return cond;
}

OFCondition scudcm::getUPS(const std::string& uid, DcmDataset& result)
{
    OFCondition cond = EC_Normal;

    /* figure out which of the accepted presentation contexts should be used */
    T_ASC_PresentationContextID presId = ASC_findAcceptedPresentationContextID(m_assoc, UID_UnifiedProcedureStepPushSOPClass);

    if (presId == 0)
    {
        _somiVLOG_ERR("No presentation context for class %s", UID_UnifiedProcedureStepPushSOPClass);
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;
    }

    T_DIMSE_Message request;
    T_DIMSE_Message response;

    DcmDataset* statusDetail = NULL;
    DcmDataset* rspDataset = NULL;

    // construct N-GET-RQ
    request.CommandField = DIMSE_N_GET_RQ;
    OFStandard::strlcpy(request.msg.NGetRQ.RequestedSOPClassUID,
        UID_UnifiedProcedureStepPushSOPClass,
        sizeof(request.msg.NGetRQ.RequestedSOPClassUID));
    OFStandard::strlcpy(request.msg.NGetRQ.RequestedSOPInstanceUID, uid, sizeof(request.msg.NGetRQ.RequestedSOPInstanceUID));
    request.msg.NGetRQ.AttributeIdentifierList = NULL;
    request.msg.NGetRQ.ListCount = 0;

    if (EC_Normal == cond)
    {
        cond = sendNRequest(presId, request, NULL, response, statusDetail, rspDataset);
    }

    if (statusDetail)
        delete statusDetail;
    if (rspDataset)
    {
        result.copyFrom(*rspDataset);
        delete rspDataset;
    }

    return cond;
}

OFCondition scudcm::deleteUPS(const std::string& uid)
{
    OFCondition cond = EC_Normal;

    /* figure out which of the accepted presentation contexts should be used */
    T_ASC_PresentationContextID presId = ASC_findAcceptedPresentationContextID(m_assoc, UID_UnifiedProcedureStepPushSOPClass);

    if (presId == 0)
    {
        _somiVLOG_ERR("No presentation context for class %s", UID_UnifiedProcedureStepPushSOPClass);
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;
    }

    T_DIMSE_Message request;
    T_DIMSE_Message response;

    DcmDataset* statusDetail = NULL;
    DcmDataset* rspDataset = NULL;

    // construct N-DELETE-RQ
    request.CommandField = DIMSE_N_DELETE_RQ;
    OFStandard::strlcpy(request.msg.NDeleteRQ.RequestedSOPClassUID,
        UID_UnifiedProcedureStepPushSOPClass,
        sizeof(request.msg.NDeleteRQ.RequestedSOPClassUID));
    OFStandard::strlcpy(
        request.msg.NDeleteRQ.RequestedSOPInstanceUID, uid, sizeof(request.msg.NDeleteRQ.RequestedSOPInstanceUID));

    if (EC_Normal == cond)
    {
        cond = sendNRequest(presId, request, NULL, response, statusDetail, rspDataset);
    }

    if (statusDetail)
        delete statusDetail;
    if (rspDataset)
        delete rspDataset;

    return cond;
}

OFCondition scudcm::createAssociation()
{
    OFCondition cond;
    DIC_NODENAME peerHost;

    /* initialize asscociation parameters, i.e. create an instance of T_ASC_Parameters*. */
    cond = ASC_createAssociationParameters(&m_params, m_maxReceivePDULength, static_cast<int>(m_acse_timeout));
    if (cond.bad())
    {
        std::string temp_str;
        _somiVLOG_ERR("Unable to create association parameters: %s", DimseCondition::dump(temp_str, cond).c_str());
        return cond;
    }

    ASC_setAPTitles(m_params, m_callingAddress.aetitle().c_str(), m_calledAddress.aetitle().c_str(), NULL);

#if 0
    /* Set the transport layer type (type of network connection) in the params */
    /* strucutre. The default is an insecure connection; where OpenSSL is  */
    /* available the user is able to request an encrypted,secure connection. */
    cond = ASC_setTransportLayerType(m_params, m_secure_connection);
    if (cond.bad())
    {
        std::string temp_str;
        _somiVLOG_ERR("Unable to set transport layer: %s", DimseCondition::dump(temp_str, cond).c_str());
        return cond;
    }
#endif

    sprintf(peerHost, "%s:%d", m_calledAddress.host().tcp_hostname().c_str(), m_calledAddress.port().tcp_port());
    ASC_setPresentationAddresses(m_params, OFStandard::getHostName().c_str(), peerHost);

    //    cond = addPresentationContext(1, querySyntax[opt_queryModel].findSyntax);
    return EC_Normal;
}

OFCondition scudcm::requestAssociation()
{
    OFCondition cond;
    std::string temp_str;

    if (!m_net || !m_params)
    {
        return EC_IllegalCall;
    }

    if (m_ctx.registrar)
        m_ctx.registrar->OnDicomOutStart(somi::net::DicomSession(getLogChainId(), m_callingAddress, m_calledAddress));

    _somiVLOG_INFO(
        "Requesting Association My IP: '%s', My AE: '%s', Remote AE: '%s', Remote Host '%s', Remote Port: %d, Timeout: %u, Max PDU: %u",
        m_callingAddress.host().toString().c_str(),
        m_callingAddress.aetitle().c_str(),
        m_calledAddress.aetitle().c_str(),
        m_calledAddress.host().tcp_hostname().c_str(),
        m_calledAddress.port().tcp_port(),
        m_acse_timeout,
        m_maxReceivePDULength);

    if (debugLevelVerbosity())
    {
        /* dump presentation contexts if required */
        _somiVLOG_DEBUG("Request Parameters:\n%s", ASC_dumpParameters(temp_str, m_params, ASC_ASSOC_RQ).c_str());
    }

    cond = ASC_requestAssociation(m_net, m_params, &m_assoc, NULL, NULL, DUL_NOBLOCK, static_cast<int>(m_acse_timeout));

    if (cond.bad())
    {
        if (cond == DUL_ASSOCIATIONREJECTED)
        {
            T_ASC_RejectParameters rej;

            ASC_getRejectParameters(m_params, &rej);
            _somiVLOG_WARN("Association Rejected:\n%s", ASC_printRejectParameters(temp_str, &rej).c_str());
            return cond;
        }
        else
        {
            if (!ASC_countPresentationContexts(m_params))
            {
                _somiLOG_WARN(
                    "No requested presentation contexts, please check if study has unknown sop classes and enable \"allow to receive unknown sop classes\" option on sending and receiving devices");
            }

            _somiVLOG_WARN("Association Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
            return cond;
        }
    }

    /* dump the connection parameters if in debug mode*/
    if (debugLevelVerbosity())
    {
        _somiVLOG_DEBUG("%s", ASC_dumpConnectionParameters(temp_str, m_assoc).c_str());
    }

    /* dump the presentation contexts which have been accepted/refused */
    if (m_showPresentationContexts || debugLevelVerbosity())
    {
        _somiVLOG_DEBUG("Association Parameters Negotiated:\n%s", ASC_dumpParameters(temp_str, m_params, ASC_ASSOC_AC).c_str());
    }

    /* count the presentation contexts which have been accepted by the SCP */
    /* If there are none, finish the execution */
    if (ASC_countAcceptedPresentationContexts(m_params) == 0)
    {
        _somiLOG_WARN("No Acceptable Presentation Contexts");
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;
    }

    /* dump general information concerning the establishment of the network connection if required */
    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO("Association Accepted (Max Send PDV: %lu)", m_assoc->sendPDVLength);
    }

    return cond;
}

OFCondition scudcm::releaseAssociation(bool abortAssoc)
{
    OFCondition cond;

    if (!m_bCanReleaseAssociation)
        return EC_Normal;

    if (m_assoc)
    {
        if (abortAssoc)
        {
            cond = ASC_abortAssociation(m_assoc);
            if (cond.bad())
            {
                std::string temp_str;

                _somiVLOG_ERR("Association Abort Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
                // return cond;
            }
        }
        else
        {
            cond = ASC_releaseAssociation(m_assoc);
            if (cond.bad())
            {
                std::string temp_str;
                _somiVLOG_WARN("Association Release Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
                //				return cond;
            }
        }
        if (m_params)
        {
            ASC_destroyAssociationParameters(&m_params);
            m_params = NULL;
            // make sure destroyAssociation does not try to free params a second time
            // (happens in case we have already have an association structure)
            if (m_assoc)
                m_assoc->params = NULL;
        }
        cond = ASC_destroyAssociation(&m_assoc);
        if (cond.bad())
        {
            std::string temp_str;
            _somiVLOG_ERR("Association Destroy Failed: %s", DimseCondition::dump(temp_str, cond).c_str());

            return cond;
        }
        m_assoc = NULL;
        if (m_ctx.registrar)
            m_ctx.registrar->OnDicomOutEnd(somi::net::DicomSession(getLogChainId(), m_callingAddress, m_calledAddress));
    }
    else
    {
        // in case if we did not start association
        if (m_params)
        {
            ASC_destroyAssociationParameters(&m_params);
            m_params = NULL;
        }
    }
    return EC_Normal;
}

static OFCondition addPresentationContextSyntaxes(T_ASC_Parameters* params,
    int presentationContextId,
    const std::string& abstractSyntax,
    const std::list<std::string>& transferSyntaxList,
    T_ASC_SC_ROLE proposedRole = ASC_SC_ROLE_DEFAULT)
{
    if (!params)
    {
        return EC_IllegalCall;
    }

    // create an array of supported/possible transfer syntaxes
    std::vector<OFStringView> transferSyntaxes;
    transferSyntaxes.resize(transferSyntaxList.size());
    std::transform(transferSyntaxList.begin(),
        transferSyntaxList.end(),
        transferSyntaxes.begin(),
        [](const std::string& str)
        {
            return OFStringView(str);
        });

    OFCondition cond = ASC_addPresentationContext(params,
        T_ASC_PresentationContextID(presentationContextId),
        abstractSyntax,
        transferSyntaxes.data(),
        static_cast<int>(transferSyntaxes.size()),
        proposedRole);

    return cond;
}

OFCondition scudcm::addCommitContext()
{
    std::list<std::string> transferSyntaxes = {
        UID_LittleEndianExplicitTransferSyntax, UID_LittleEndianImplicitTransferSyntax, UID_BigEndianExplicitTransferSyntax
    };

    OFCondition cond
        = addPresentationContextSyntaxes(m_params, m_context_pid, UID_StorageCommitmentPushModelSOPClass, transferSyntaxes);

    m_context_pid += 2;

    return cond;
}

OFCondition scudcm::addMPPSContext()
{
    std::list<std::string> transferSyntaxes = {
        UID_LittleEndianExplicitTransferSyntax, UID_LittleEndianImplicitTransferSyntax, UID_BigEndianExplicitTransferSyntax
    };

    OFCondition cond
        = addPresentationContextSyntaxes(m_params, m_context_pid, UID_ModalityPerformedProcedureStepSOPClass, transferSyntaxes);

    m_context_pid += 2;

    return cond;
}

OFCondition scudcm::addPresentationContext(T_ASC_Parameters* params)
{
    if (!m_params)
    {
        _somiLOG_ERR("association must be created before");
        return EC_IllegalCall;
    }

    T_ASC_PresentationContext pc;
    OFCondition cond = EC_Normal;

    int n = ASC_countPresentationContexts(params);
    for (int i = 0; i < n; i++)
    {
        cond = ASC_getPresentationContext(params, i, &pc);
        if (cond.bad())
            return cond;

        unsigned int m = pc.transferSyntaxCount;
        OFStringView* pts = new OFStringView[m]{};
        if (!pts)
            return EC_MemoryExhausted;

        for (unsigned int j = 0; j < m; j++)
        {
            pts[j] = pc.proposedTransferSyntaxes[j];
        }
        cond = ASC_addPresentationContext(
            params, pc.presentationContextID, pc.abstractSyntax, pts, static_cast<int>(m), pc.proposedRole);
        delete[] pts;

        if (cond.bad())
            return cond;
    }

    return cond;
}

OFCondition scudcm::addPresentationContext(
    const std::string& sopClass, const std::list<std::string>& sopTransferSyntaxes, bool combineSyntaxes)
{
    if (!m_params)
    {
        _somiLOG_ERR("association must be created before");
        return EC_IllegalCall;
    }

    std::list<std::string> fallbackSyntaxes, transferSyntaxes;
    std::string preferredTransferSyntax;
    OFCondition cond;

    if (m_networkTransferSyntax == EXS_Unknown)
    {
        if (sopTransferSyntaxes.empty())
        {
            /* gLocalByteOrder is defined in dcxfer.h */
            if (gLocalByteOrder == EBO_LittleEndian)
            {
                /* we are on a little endian machine */
                preferredTransferSyntax = UID_LittleEndianExplicitTransferSyntax;
            }
            else
            {
                /* we are on a big endian machine */
                preferredTransferSyntax = UID_BigEndianExplicitTransferSyntax;
            }
            transferSyntaxes.push_back(preferredTransferSyntax);
        }
        else
        {
            transferSyntaxes = sopTransferSyntaxes;
        }
    }
    else
    {
        DcmXfer xfer(m_networkTransferSyntax);
        preferredTransferSyntax = xfer.getXferID();

        transferSyntaxes.push_back(preferredTransferSyntax);
    }

    // enable fallback context only if we have decompression codecs

    // If little endian implicit is preferred then we don't need any fallback syntaxes
    // because it is the default transfer syntax and all applications must support it.
    if (m_networkTransferSyntax != EXS_LittleEndianImplicit)
    {
        // добавляем стандартные синтаксисы как запасные но только если их нет в списке
        if (std::find(transferSyntaxes.begin(), transferSyntaxes.end(), UID_LittleEndianImplicitTransferSyntax)
            == transferSyntaxes.end())
            fallbackSyntaxes.push_back(UID_LittleEndianImplicitTransferSyntax);
        if (std::find(transferSyntaxes.begin(), transferSyntaxes.end(), UID_BigEndianExplicitTransferSyntax)
            == transferSyntaxes.end())
            fallbackSyntaxes.push_back(UID_BigEndianExplicitTransferSyntax);
        if (std::find(transferSyntaxes.begin(), transferSyntaxes.end(), UID_LittleEndianExplicitTransferSyntax)
            == transferSyntaxes.end())
            fallbackSyntaxes.push_back(UID_LittleEndianExplicitTransferSyntax);
    }

    if (combineSyntaxes)
    {
        transferSyntaxes.splice(transferSyntaxes.end(), fallbackSyntaxes);
        cond = addPresentationContextSyntaxes(m_params, m_context_pid, sopClass, transferSyntaxes);
        m_context_pid += 2;
    }
    else
    {
        cond = addPresentationContextSyntaxes(m_params, m_context_pid, sopClass, transferSyntaxes);
        m_context_pid += 2;
        if (fallbackSyntaxes.size())
        {
            cond = addPresentationContextSyntaxes(m_params, m_context_pid, sopClass, fallbackSyntaxes);
            m_context_pid += 2;
        }
    }

    return cond;
}

OFCondition scudcm::createPresentationContexts(const somi::net::DicomSession& session,
    const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
    T_ASC_SC_ROLE proposedRole,
    bool skipUnknownSOPClasses)
{
    if (!m_params)
        return EC_InvalidValue;

    if (!m_ctx.syntaxConfig)
        return EC_IllegalCall;

    return proposedRole == ASC_SC_ROLE_SCP
        ? m_ctx.syntaxConfig->createSCPContexts(session,
              m_local_device_idx,
              m_remote_device_idx,
              *m_params,
              m_context_pid,
              pSOPClassesAndTransferSyntaxes,
              skipUnknownSOPClasses)
        : m_ctx.syntaxConfig->createSCUContexts(
              session, m_remote_device_idx, *m_params, m_context_pid, pSOPClassesAndTransferSyntaxes, skipUnknownSOPClasses);
}

bool scudcm::areSOPClassesAccepted(const std::unordered_map<std::string, int>& pSOPClasses) const
{
    OFCondition cond = EC_Normal;
    int i;
    T_ASC_PresentationContext pc;

    for (const auto& sop : pSOPClasses)
    {
        bool sopFound = false;
        int n = ASC_countPresentationContexts(m_params);
        for (i = 0; i < n; i++)
        {
            cond = ASC_getPresentationContext(m_params, i, &pc);
            if (cond.bad())
                return false;

            if (pc.resultReason == ASC_P_ACCEPTANCE && pc.acceptedRole == ASC_SC_ROLE_SCP)
            {
                if (sop.first == pc.abstractSyntax)
                {
                    sopFound = true;
                    break;
                }
            }
        }
        if (!sopFound)
        {
            _somiVLOG_DEBUG("SOP Class UID %s was rejected", sop.first.c_str());
            return false;
        }
    }
    return true;
}

bool scudcm::hasRequestedPresentationContext(const std::string& SOPClassUID)
{
    DUL_PRESENTATIONCONTEXT* pc;
    LST_HEAD** l;
    bool found = false;

    if (m_params->DULparams.requestedPresentationContext == NULL)
        return false;

    l = &m_params->DULparams.requestedPresentationContext;
    pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
    (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));
    while (pc && !found)
    {
        found = SOPClassUID == pc->abstractSyntax;
        if (!found)
            pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
    }
    return found;
}

T_ASC_PresentationContextID scudcm::findRequestedPresentationContextID(
    const std::string& abstractSyntax, const char* transferSyntax) const
{
    DUL_PRESENTATIONCONTEXT* pc;
    LST_HEAD** l;
    T_ASC_PresentationContextID pcid = 0;

    if (m_params->DULparams.requestedPresentationContext == NULL)
        return false;

    l = &m_params->DULparams.requestedPresentationContext;
    pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
    (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));
    while (pc && pcid == 0)
    {
        if (abstractSyntax == pc->abstractSyntax)
        {
            if (transferSyntax)
            {
                DUL_TRANSFERSYNTAX* transfer;
                transfer = reinterpret_cast<DUL_TRANSFERSYNTAX*>(LST_Head(&pc->proposedTransferSyntax));
                if (transfer != NULL)
                    (void) LST_Position(&pc->proposedTransferSyntax, reinterpret_cast<LST_NODE*>(transfer));

                while (transfer != NULL)
                {
                    if (!strncmp(transferSyntax, transfer->transferSyntax, sizeof(transfer->transferSyntax) - 1))
                    {
                        pcid = pc->presentationContextID;
                        break;
                    }
                    transfer = reinterpret_cast<DUL_TRANSFERSYNTAX*>(LST_Next(&pc->proposedTransferSyntax));
                }
            }
            else
            {
                pcid = pc->presentationContextID;
            }
        }
        if (pcid == 0)
            pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
    }
    return pcid;
}

T_ASC_PresentationContextID scudcm::findAcceptedPresentationContextID(
    const std::string& abstractSyntax, const char* transferSyntax) const
{
    DUL_PRESENTATIONCONTEXT* pc;
    LST_HEAD** l;
    bool found = false;

    if (abstractSyntax.empty())
        return 0;

    if (m_assoc == NULL || m_assoc->params == NULL || m_assoc->params->DULparams.acceptedPresentationContext == NULL)
        return 0;

    /* first of all we look for a presentation context
     * matching both abstract and transfer syntax
     */
    l = &m_assoc->params->DULparams.acceptedPresentationContext;
    if (transferSyntax != NULL)
    {
        pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
        (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));
        while (pc && !found)
        {
            if (pc->result == ASC_P_ACCEPTANCE
                && (m_bIsAcceptor ? ((pc->acceptedSCRole == DUL_SC_ROLE_SCP) || (pc->acceptedSCRole == DUL_SC_ROLE_SCUSCP))
                                  : ((pc->acceptedSCRole != DUL_SC_ROLE_SCP) && (pc->acceptedSCRole != DUL_SC_ROLE_NONE))))
            {
                found = (abstractSyntax == pc->abstractSyntax) && (strcmp(pc->acceptedTransferSyntax, transferSyntax) == 0);
            }
            if (!found)
                pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
        }
        if (found)
            return pc->presentationContextID;
    }

    /* now we look for an explicit VR uncompressed PC. */
    l = &m_assoc->params->DULparams.acceptedPresentationContext;
    pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
    (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));
    while (pc && !found)
    {
        if (pc->result == ASC_P_ACCEPTANCE
            && (m_bIsAcceptor ? ((pc->acceptedSCRole == DUL_SC_ROLE_SCP) || (pc->acceptedSCRole == DUL_SC_ROLE_SCUSCP))
                              : ((pc->acceptedSCRole != DUL_SC_ROLE_SCP) && (pc->acceptedSCRole != DUL_SC_ROLE_NONE))))
        {
            found = (abstractSyntax == pc->abstractSyntax)
                && ((strcmp(pc->acceptedTransferSyntax, UID_LittleEndianExplicitTransferSyntax) == 0)
                    || (strcmp(pc->acceptedTransferSyntax, UID_BigEndianExplicitTransferSyntax) == 0));
        }
        if (!found)
            pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
    }
    if (found)
        return pc->presentationContextID;

    /* now we look for an implicit VR uncompressed PC. */
    l = &m_assoc->params->DULparams.acceptedPresentationContext;
    pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
    (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));
    while (pc && !found)
    {
        if (pc->result == ASC_P_ACCEPTANCE
            && (m_bIsAcceptor ? ((pc->acceptedSCRole == DUL_SC_ROLE_SCP) || (pc->acceptedSCRole == DUL_SC_ROLE_SCUSCP))
                              : ((pc->acceptedSCRole != DUL_SC_ROLE_SCP) && (pc->acceptedSCRole != DUL_SC_ROLE_NONE))))
        {
            found = (abstractSyntax == pc->abstractSyntax)
                && (strcmp(pc->acceptedTransferSyntax, UID_LittleEndianImplicitTransferSyntax) == 0);
        }
        if (!found)
            pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
    }
    if (found)
        return pc->presentationContextID;

    /* finally we accept everything we get.
       returns 0 if abstract syntax is not supported
     */
    l = &m_assoc->params->DULparams.acceptedPresentationContext;
    pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
    (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));
    while (pc && !found)
    {
        if (pc->result == ASC_P_ACCEPTANCE
            && (m_bIsAcceptor ? ((pc->acceptedSCRole == DUL_SC_ROLE_SCP) || (pc->acceptedSCRole == DUL_SC_ROLE_SCUSCP))
                              : ((pc->acceptedSCRole != DUL_SC_ROLE_SCP) && (pc->acceptedSCRole != DUL_SC_ROLE_NONE))))
        {
            found = (abstractSyntax == pc->abstractSyntax);
        }
        if (!found)
            pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
    }
    if (found)
        return pc->presentationContextID;

    return 0;
}

OFCondition scudcm::findAcceptedTransferSyntaxes(const std::string& abstractSyntax,
    const std::string& prefXferSyntax,
    std::vector<std::pair<T_ASC_PresentationContextID, std::string>>& resXferSyntaxes) const
{
    DUL_PRESENTATIONCONTEXT* pc;
    LST_HEAD** l;

    if (abstractSyntax.empty())
        return EC_IllegalCall;

    if ((m_assoc == NULL) || (m_assoc->params == NULL))
        return EC_IllegalCall;

    if (m_assoc->params->DULparams.acceptedPresentationContext == NULL)
        return EC_IllegalCall;

    /* first of all we look for a presentation context
     * matching both abstract and transfer syntax
     */
    l = &m_assoc->params->DULparams.acceptedPresentationContext;
    if (!prefXferSyntax.empty())
    {
        pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
        (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));
        while (pc)
        {
            if (pc->result == ASC_P_ACCEPTANCE
                && (m_bIsAcceptor ? ((pc->acceptedSCRole == DUL_SC_ROLE_SCP) || (pc->acceptedSCRole == DUL_SC_ROLE_SCUSCP))
                                  : ((pc->acceptedSCRole != DUL_SC_ROLE_SCP) && (pc->acceptedSCRole != DUL_SC_ROLE_NONE))))
            {
                if ((abstractSyntax == pc->abstractSyntax) && (prefXferSyntax == pc->acceptedTransferSyntax))
                {
                    resXferSyntaxes.emplace_back(pc->presentationContextID, prefXferSyntax);
                    break;
                }
            }
            pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
        }
    }

    /* now we look for an explicit VR uncompressed PC. */
    l = &m_assoc->params->DULparams.acceptedPresentationContext;
    pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
    (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));
    bool foundLEX = false, foundBEX = false;
    while (pc && !(foundLEX && foundBEX))
    {
        if (pc->result == ASC_P_ACCEPTANCE
            && (m_bIsAcceptor ? ((pc->acceptedSCRole == DUL_SC_ROLE_SCP) || (pc->acceptedSCRole == DUL_SC_ROLE_SCUSCP))
                              : ((pc->acceptedSCRole != DUL_SC_ROLE_SCP) && (pc->acceptedSCRole != DUL_SC_ROLE_NONE))))
        {
            if (abstractSyntax == pc->abstractSyntax)
            {
                if (!foundLEX)
                {
                    if (strcmp(pc->acceptedTransferSyntax, UID_LittleEndianExplicitTransferSyntax) == 0)
                    {
                        resXferSyntaxes.emplace_back(pc->presentationContextID, UID_LittleEndianExplicitTransferSyntax);
                        foundLEX = true;
                    }
                }
                if (!foundBEX)
                {
                    if (strcmp(pc->acceptedTransferSyntax, UID_BigEndianExplicitTransferSyntax) == 0)
                    {
                        resXferSyntaxes.emplace_back(pc->presentationContextID, UID_BigEndianExplicitTransferSyntax);
                        foundLEX = true;
                    }
                }
            }
        }
        pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
    }

    /* now we look for an implicit VR uncompressed PC. */
    l = &m_assoc->params->DULparams.acceptedPresentationContext;
    pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
    (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));
    while (pc)
    {
        if (pc->result == ASC_P_ACCEPTANCE
            && (m_bIsAcceptor ? ((pc->acceptedSCRole == DUL_SC_ROLE_SCP) || (pc->acceptedSCRole == DUL_SC_ROLE_SCUSCP))
                              : ((pc->acceptedSCRole != DUL_SC_ROLE_SCP) && (pc->acceptedSCRole != DUL_SC_ROLE_NONE))))
        {
            if (abstractSyntax == pc->abstractSyntax)
            {
                if (strcmp(pc->acceptedTransferSyntax, UID_LittleEndianImplicitTransferSyntax) == 0)
                {
                    resXferSyntaxes.emplace_back(pc->presentationContextID, UID_LittleEndianImplicitTransferSyntax);
                    break;
                }
            }
        }
        pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
    }

    /* finally we accept everything we get.
     */
    l = &m_assoc->params->DULparams.acceptedPresentationContext;
    pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
    (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));
    while (pc)
    {
        if (pc->result == ASC_P_ACCEPTANCE
            && (m_bIsAcceptor ? ((pc->acceptedSCRole == DUL_SC_ROLE_SCP) || (pc->acceptedSCRole == DUL_SC_ROLE_SCUSCP))
                              : ((pc->acceptedSCRole != DUL_SC_ROLE_SCP) && (pc->acceptedSCRole != DUL_SC_ROLE_NONE))))
        {
            if (abstractSyntax == pc->abstractSyntax)
            {
                resXferSyntaxes.emplace_back(pc->presentationContextID, pc->acceptedTransferSyntax);
                break;
            }
        }
        pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
    }

    return EC_Normal;
}


// 1. if dst is set and differ from src this function clones the sequence
// 2. if dst is NULL or equal to the src function will just create sequence if it does not exist
static void _mpps_prepare_seq(DcmItem* src,
    DcmItem& dst,
    const DcmTagKey& key,
    bool createSeq = true,
    bool addFirstItem = true,
    DcmSequenceOfItems** seqOut = NULL,
    DcmItem** itemOut = NULL)
{
    DcmSequenceOfItems* seq = NULL;
    DcmItem* item = NULL;

    if (src && src != std::addressof(dst))
    {
        if (src->findAndGetSequence(key, seq, false, true).bad())
        {
            if (createSeq)
                seq = new DcmSequenceOfItems(key);
        }
        if (seq)
            dst.insert(seq, true);
    }
    else
    {
        if (dst.findAndGetSequence(key, seq).bad())
        {
            if (createSeq)
            {
                seq = new DcmSequenceOfItems(key);
                dst.insert(seq, true);
            }
        }
    }

    if (seq && addFirstItem)
    {
        if (seq->card() == 0)
        {
            item = new DcmItem();
            seq->append(item);
        }
        else
        {
            item = seq->getItem(0);
        }
    }

    if (seqOut)
        *seqOut = seq;

    if (itemOut)
        *itemOut = item;
}

OFCondition scudcm::createMPPS(
    std::string& uid, std::string& ppsId, const std::string& perfomedAE, const std::string& ppsStatus, DcmDataset& srcDSet)
{
    OFCondition cond = EC_Normal;

    /* figure out which of the accepted presentation contexts should be used */
    T_ASC_PresentationContextID presId
        = ASC_findAcceptedPresentationContextID(m_assoc, UID_ModalityPerformedProcedureStepSOPClass);

    if (presId == 0)
    {
        _somiLOG_ERR("No MPPS presentation context");
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;
    }

    T_DIMSE_Message request;
    T_DIMSE_Message response;

    DcmDataset dataset;
    DcmDataset* statusDetail = NULL;
    DcmDataset* rspDataset = NULL;

    // construct N-CREATE-RQ
    request.CommandField = DIMSE_N_CREATE_RQ;
    request.msg.NCreateRQ.MessageID = m_assoc->nextMsgID++;
    OFStandard::strlcpy(request.msg.NCreateRQ.AffectedSOPClassUID,
        UID_ModalityPerformedProcedureStepSOPClass,
        sizeof(request.msg.NCreateRQ.AffectedSOPClassUID));

    if (uid.size() > 0)
    {
        OFStandard::strlcpy(
            request.msg.NCreateRQ.AffectedSOPInstanceUID, uid, sizeof(request.msg.NCreateRQ.AffectedSOPInstanceUID));
        request.msg.NCreateRQ.opts = O_NCREATE_AFFECTEDSOPINSTANCEUID;
    }
    else
    {
        request.msg.NCreateRQ.AffectedSOPInstanceUID[0] = 0;
        request.msg.NCreateRQ.opts = 0;
    }

    std::string str;

    if (srcDSet.findAndGetOFStringArray(DCM_SpecificCharacterSet, str).good() && str.length())
    {
        dataset.putAndInsertOFStringArray(DCM_SpecificCharacterSet, str);
    }

    // Scheduled Step Attributes Sequence
    {
        DcmSequenceOfItems* saasq = NULL;
        DcmItem* saas = NULL;

        _mpps_prepare_seq(&srcDSet, dataset, DCM_ScheduledStepAttributesSequence, true, true, &saasq, &saas);

        // study instance uid
        if (srcDSet.findAndGetOFStringArray(DCM_StudyInstanceUID, str).good())
        {
            saas->putAndInsertOFStringArray(DCM_StudyInstanceUID, str);
        }
        else
        {
            // generate uid ?
        }

        // Referenced Study Sequence
        DcmSequenceOfItems* rssq = NULL;
        DcmItem* rss = NULL;

        _mpps_prepare_seq(NULL, *saas, DCM_ReferencedStudySequence, true, true, &rssq, &rss);

        // Accession Number
        if (srcDSet.findAndGetOFStringArray(DCM_AccessionNumber, str).good())
        {
            saas->putAndInsertOFStringArray(DCM_AccessionNumber, str);
        }

        // Requested Procedure ID
        if (srcDSet.findAndGetOFStringArray(DCM_RequestedProcedureID, str).good())
        {
            saas->putAndInsertOFStringArray(DCM_RequestedProcedureID, str);
        }

        // Requested Procedure Description
        if (srcDSet.findAndGetOFStringArray(DCM_RequestedProcedureDescription, str).good())
        {
            saas->putAndInsertOFStringArray(DCM_RequestedProcedureDescription, str);
        }

        DcmSequenceOfItems* rpcsq = NULL;
        DcmItem* rpc = NULL;

        _mpps_prepare_seq(NULL, *saas, DCM_RequestedProcedureCodeSequence, true, true, &rpcsq, &rpc);

        // Scheduled Procedure Step ID
        if (srcDSet.findAndGetOFStringArray(DCM_ScheduledProcedureStepID, str).good())
        {
            saas->putAndInsertOFStringArray(DCM_ScheduledProcedureStepID, str);
        }

        // Scheduled Procedure Step Description
        if (srcDSet.findAndGetOFStringArray(DCM_ScheduledProcedureStepDescription, str).good())
        {
            saas->putAndInsertOFStringArray(DCM_ScheduledProcedureStepDescription, str);
        }

        // Scheduled Protocol Code Sequence
        DcmSequenceOfItems* spcsq = NULL;
        DcmItem* spc = NULL;

        _mpps_prepare_seq(NULL, *saas, DCM_ScheduledProtocolCodeSequence, true, true, &spcsq, &spc);
    }

    if (srcDSet.findAndGetOFStringArray(DCM_PatientName, str).good())
    {
        dataset.putAndInsertOFStringArray(DCM_PatientName, str);
    }

    if (srcDSet.findAndGetOFStringArray(DCM_PatientID, str).good())
    {
        dataset.putAndInsertOFStringArray(DCM_PatientID, str);
    }

    if (srcDSet.findAndGetOFStringArray(DCM_PatientBirthDate, str).good())
    {
        dataset.putAndInsertOFStringArray(DCM_PatientBirthDate, str);
    }
    else
    {
        dataset.putAndInsertOFStringArray(DCM_PatientBirthDate, "");
    }

    if (srcDSet.findAndGetOFStringArray(DCM_PatientSex, str).good())
    {
        dataset.putAndInsertOFStringArray(DCM_PatientSex, str);
    }
    else
    {
        dataset.putAndInsertOFStringArray(DCM_PatientSex, "");
    }

    _mpps_prepare_seq(&srcDSet, dataset, DCM_OtherPatientIDsSequence, false);

    _mpps_prepare_seq(&srcDSet, dataset, DCM_ReferencedPatientSequence, false);

    _mpps_prepare_seq(&srcDSet, dataset, DCM_IssuerOfPatientIDQualifiersSequence, false);

    if (srcDSet.findAndGetOFStringArray(DCM_AdmissionID, str).good())
    {
        dataset.putAndInsertOFStringArray(DCM_AdmissionID, str);
        _mpps_prepare_seq(&srcDSet, dataset, DCM_IssuerOfAdmissionIDSequence, false);
    }

    if (srcDSet.findAndGetOFStringArray(DCM_ServiceEpisodeID, str).good())
    {
        dataset.putAndInsertOFStringArray(DCM_ServiceEpisodeID, str);
        _mpps_prepare_seq(&srcDSet, dataset, DCM_IssuerOfServiceEpisodeIDSequence, false);

        if (srcDSet.findAndGetOFStringArray(DCM_ServiceEpisodeDescription, str).good())
        {
            dataset.putAndInsertOFStringArray(DCM_ServiceEpisodeDescription, str);
        }
    }

    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepID, ppsId);

    dataset.putAndInsertOFStringArray(DCM_PerformedStationAETitle, perfomedAE);

    // todo: add to input parameters ?
    dataset.putAndInsertOFStringArray(DCM_PerformedStationName, "");
    dataset.putAndInsertOFStringArray(DCM_PerformedLocation, "");

    DcmDate::getCurrentDate(str);
    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepStartDate, str);

    DcmTime::getCurrentTime(str);
    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepStartTime, str);

    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepStatus, ppsStatus);

    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepDescription, "");

    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureTypeDescription, "");

    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepEndDate, "");

    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepEndTime, "");

    if (srcDSet.findAndGetOFStringArray(DCM_Modality, str).good() && str.length())
    {
        dataset.putAndInsertOFStringArray(DCM_Modality, str);
    }
    else
    {
        dataset.putAndInsertOFStringArray(DCM_Modality, "OT");
    }

    if (srcDSet.findAndGetOFStringArray(DCM_StudyID, str).good())
    {
        dataset.putAndInsertOFStringArray(DCM_StudyID, str);
    }
    else
    {
        dataset.putAndInsertOFStringArray(DCM_StudyID, "");
    }

    _mpps_prepare_seq(&srcDSet, dataset, DCM_ProcedureCodeSequence, true, true);

    _mpps_prepare_seq(&srcDSet, dataset, DCM_PerformedProtocolCodeSequence, true, true);

    _mpps_prepare_seq(&srcDSet, dataset, DCM_PerformedSeriesSequence, true, true);

    _mpps_prepare_seq(&srcDSet, dataset, DCM_BillingProcedureStepSequence, false);
    _mpps_prepare_seq(&srcDSet, dataset, DCM_FilmConsumptionSequence, false);
    _mpps_prepare_seq(&srcDSet, dataset, DCM_BillingSuppliesAndDevicesSequence, false);
    _mpps_prepare_seq(&srcDSet, dataset, DCM_QuantitySequence, false);

    if (EC_Normal == cond)
    {
        cond = sendNRequest(presId, request, &dataset, response, statusDetail, rspDataset);
        if (cond.good())
        {
            // if response contains SOP Instance UID, copy it.
            if (response.msg.NCreateRSP.opts & O_NCREATE_AFFECTEDSOPINSTANCEUID)
            {
                uid = response.msg.NCreateRSP.AffectedSOPInstanceUID;
            }

            Uint16 statusCode = response.msg.NSetRSP.DimseStatus;
            if (statusCode == STATUS_Success)
            {
            }
            else if (DICOM_WARNING_STATUS(statusCode))
            {
                _somiVLOG_WARN("MPPS SCU: N-SET Warning: Response Status: %s", DU_nsetStatusString(statusCode));
            }
            else
            {
                std::string tmp_str;
                somi::strutil::format(
                    tmp_str, 1024, "MPPS SCU: N-SET Failed: Response Status: %s", DU_nsetStatusString(statusCode));
                _somiLOG_ERR(tmp_str);
                cond = makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, tmp_str.c_str());
            }
        }
    }

    if (statusDetail)
        delete statusDetail;
    if (rspDataset)
        delete rspDataset;

    return cond;
}

OFCondition scudcm::updateMPPS(const std::string& uid, const std::string& ppsStatus, DcmDataset& srcDSet)
{
    OFCondition cond = EC_Normal;

    /* figure out which of the accepted presentation contexts should be used */
    T_ASC_PresentationContextID presId
        = ASC_findAcceptedPresentationContextID(m_assoc, UID_ModalityPerformedProcedureStepSOPClass);

    if (presId == 0)
    {
        _somiLOG_ERR("No MPPS presentation context");
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;
    }

    T_DIMSE_Message request;
    T_DIMSE_Message response;

    DcmDataset dataset;
    DcmDataset* statusDetail = NULL;
    DcmDataset* rspDataset = NULL;

    // construct N-SET-RQ
    request.CommandField = DIMSE_N_SET_RQ;
    request.msg.NSetRQ.MessageID = m_assoc->nextMsgID++;
    OFStandard::strlcpy(request.msg.NSetRQ.RequestedSOPClassUID,
        UID_ModalityPerformedProcedureStepSOPClass,
        sizeof(request.msg.NSetRQ.RequestedSOPClassUID));
    OFStandard::strlcpy(request.msg.NSetRQ.RequestedSOPInstanceUID, uid, sizeof(request.msg.NSetRQ.RequestedSOPInstanceUID));

    std::string str;

    if (srcDSet.findAndGetOFStringArray(DCM_SpecificCharacterSet, str).good() && str.length())
    {
        dataset.putAndInsertOFStringArray(DCM_SpecificCharacterSet, str);
    }

    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepStatus, ppsStatus);

    DcmDate::getCurrentDate(str);
    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepEndDate, str);

    DcmTime::getCurrentTime(str);
    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepEndTime, str);

    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureStepDescription, "");

    dataset.putAndInsertOFStringArray(DCM_PerformedProcedureTypeDescription, "");

    _mpps_prepare_seq(&srcDSet, dataset, DCM_ProcedureCodeSequence, false);

    _mpps_prepare_seq(&srcDSet, dataset, DCM_PerformedProtocolCodeSequence, false);

    if (srcDSet.findAndGetOFStringArray(DCM_CommentsOnThePerformedProcedureStep, str).good())
    {
        dataset.putAndInsertOFStringArray(DCM_CommentsOnThePerformedProcedureStep, str);
    }
    _mpps_prepare_seq(&srcDSet, dataset, DCM_PerformedProcedureStepDiscontinuationReasonCodeSequence, false);

    // Performed Series Sequence
    {
        DcmSequenceOfItems* pssq = NULL;
        DcmItem* pss = NULL;
        _mpps_prepare_seq(&srcDSet, dataset, DCM_PerformedSeriesSequence, true, true, &pssq, &pss);

        if (srcDSet.findAndGetOFStringArray(DCM_PerformingPhysicianName, str).good())
        {
            pss->putAndInsertOFStringArray(DCM_PerformingPhysicianName, str);
        }

        if (srcDSet.findAndGetOFStringArray(DCM_ProtocolName, str).good())
        {
            pss->putAndInsertOFStringArray(DCM_ProtocolName, str);
        }

        if (srcDSet.findAndGetOFStringArray(DCM_OperatorsName, str).good())
        {
            pss->putAndInsertOFStringArray(DCM_OperatorsName, str);
        }

        if (srcDSet.findAndGetOFStringArray(DCM_SeriesInstanceUID, str).good())
        {
            pss->putAndInsertOFStringArray(DCM_SeriesInstanceUID, str);
        }

        if (srcDSet.findAndGetOFStringArray(DCM_SeriesDescription, str).good())
        {
            pss->putAndInsertOFStringArray(DCM_SeriesDescription, str);
        }

        if (srcDSet.findAndGetOFStringArray(DCM_RetrieveAETitle, str).good())
        {
            pss->putAndInsertOFStringArray(DCM_RetrieveAETitle, str);
        }
    }

    _mpps_prepare_seq(&srcDSet, dataset, DCM_BillingProcedureStepSequence, false);
    _mpps_prepare_seq(&srcDSet, dataset, DCM_FilmConsumptionSequence, false);
    _mpps_prepare_seq(&srcDSet, dataset, DCM_BillingSuppliesAndDevicesSequence, false);
    _mpps_prepare_seq(&srcDSet, dataset, DCM_QuantitySequence, false);

    if (EC_Normal == cond)
    {
        cond = sendNRequest(presId, request, &dataset, response, statusDetail, rspDataset);
        if (cond.good())
        {
            Uint16 statusCode = response.msg.NSetRSP.DimseStatus;
            if (statusCode == STATUS_Success)
            {
            }
            else if (DICOM_WARNING_STATUS(statusCode))
            {
                _somiVLOG_WARN("MPPS SCU: N-SET Warning: Response Status: %s", DU_nsetStatusString(statusCode));
            }
            else
            {
                std::string tmp_str;
                somi::strutil::format(
                    tmp_str, 1024, "MPPS SCU: N-SET Failed: Response Status: %s", DU_nsetStatusString(statusCode));
                _somiLOG_ERR(tmp_str);
                cond = makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, tmp_str.c_str());
            }
        }
    }

    if (statusDetail)
        delete statusDetail;
    if (rspDataset)
        delete rspDataset;

    return cond;
}

OFCondition scudcm::sendNRequest(T_ASC_PresentationContextID presId,
    T_DIMSE_Message& request,
    DcmDataset* rqDataSet,
    T_DIMSE_Message& response,
    DcmDataset*& statusDetail,
    DcmDataset*& rspDataset,
    SomiDcmNEventReportCallback* eventHandler)
{
    OFCondition cond = EC_Normal;
    T_DIMSE_Command expectedResponse;
    DIC_US expectedMessageID = 0;

    if (m_assoc == NULL)
    {
        return DIMSE_ILLEGALASSOCIATION;
    }

    T_DIMSE_DataSetType datasetType = DIMSE_DATASET_NULL;
    if (rqDataSet && (rqDataSet->card() > 0))
        datasetType = DIMSE_DATASET_PRESENT;

    switch (request.CommandField)
    {
        case DIMSE_N_GET_RQ:
            request.msg.NGetRQ.DataSetType = datasetType;
            expectedResponse = DIMSE_N_GET_RSP;
            request.msg.NGetRQ.MessageID = m_assoc->nextMsgID++;
            expectedMessageID = request.msg.NGetRQ.MessageID;
            break;
        case DIMSE_N_SET_RQ:
            request.msg.NSetRQ.DataSetType = datasetType;
            expectedResponse = DIMSE_N_SET_RSP;
            request.msg.NSetRQ.MessageID = m_assoc->nextMsgID++;
            expectedMessageID = request.msg.NSetRQ.MessageID;
            break;
        case DIMSE_N_ACTION_RQ:
            request.msg.NActionRQ.DataSetType = datasetType;
            expectedResponse = DIMSE_N_ACTION_RSP;
            request.msg.NActionRQ.MessageID = m_assoc->nextMsgID++;
            expectedMessageID = request.msg.NActionRQ.MessageID;
            break;
        case DIMSE_N_CREATE_RQ:
            request.msg.NCreateRQ.DataSetType = datasetType;
            expectedResponse = DIMSE_N_CREATE_RSP;
            request.msg.NCreateRQ.MessageID = m_assoc->nextMsgID++;
            expectedMessageID = request.msg.NCreateRQ.MessageID;
            break;
        case DIMSE_N_DELETE_RQ:
            request.msg.NDeleteRQ.DataSetType = datasetType;
            expectedResponse = DIMSE_N_DELETE_RSP;
            request.msg.NDeleteRQ.MessageID = m_assoc->nextMsgID++;
            expectedMessageID = request.msg.NDeleteRQ.MessageID;
            break;
        case DIMSE_N_EVENT_REPORT_RQ:
            request.msg.NEventReportRQ.DataSetType = datasetType;
            expectedResponse = DIMSE_N_EVENT_REPORT_RSP;
            request.msg.NEventReportRQ.MessageID = m_assoc->nextMsgID++;
            expectedMessageID = request.msg.NEventReportRQ.MessageID;
            break;
        default:
            return DIMSE_BADCOMMANDTYPE;
            /* break; */
    }

    dumpNMessage(request, rqDataSet, true);
    cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presId, &request, NULL, rqDataSet, NULL, NULL);
    if (cond.bad())
        return cond;

    T_ASC_PresentationContextID thisPresId;
    T_DIMSE_Message eventReportRsp;
    DIC_US eventReportStatus;
    do
    {
        thisPresId = presId;
        statusDetail = NULL;
        cond = DIMSE_receiveCommand(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &thisPresId, &response, &statusDetail);
        if (cond.bad())
            return cond;

        if (response.CommandField == DIMSE_N_EVENT_REPORT_RQ)
        {
            /* handle N-EVENT-REPORT-RQ */
            rspDataset = NULL;
            if (response.msg.NEventReportRQ.DataSetType == DIMSE_DATASET_PRESENT)
            {
                cond = DIMSE_receiveDataSetInMemory(
                    m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &thisPresId, &rspDataset, NULL, NULL);
                if (cond.bad())
                    return cond;
            }
            dumpNMessage(response, rspDataset, false);
            // call event handler if registered
            eventReportStatus = STATUS_Success;
            if (eventHandler)
                eventReportStatus = eventHandler->handleNEventReport(
                    request.msg.NEventReportRQ, response.msg.NEventReportRSP, rspDataset, statusDetail);

            if (rspDataset)
                delete rspDataset;
            rspDataset = NULL;
            if (statusDetail)
                delete statusDetail;
            statusDetail = NULL;

            // send back N-EVENT-REPORT-RSP */
            eventReportRsp.CommandField = DIMSE_N_EVENT_REPORT_RSP;
            eventReportRsp.msg.NEventReportRSP.MessageIDBeingRespondedTo = response.msg.NEventReportRQ.MessageID;
            eventReportRsp.msg.NEventReportRSP.EventTypeID = response.msg.NEventReportRQ.EventTypeID;
            eventReportRsp.msg.NEventReportRSP.DimseStatus = eventReportStatus;
            eventReportRsp.msg.NEventReportRSP.DataSetType = DIMSE_DATASET_NULL;
            eventReportRsp.msg.NEventReportRSP.opts = O_NEVENTREPORT_EVENTTYPEID;
            eventReportRsp.msg.NEventReportRSP.AffectedSOPClassUID[0] = 0;
            eventReportRsp.msg.NEventReportRSP.AffectedSOPInstanceUID[0] = 0;
            dumpNMessage(eventReportRsp, NULL, true);
            cond = DIMSE_sendMessageUsingMemoryData(m_assoc, thisPresId, &eventReportRsp, NULL, NULL, NULL, NULL);
            if (cond.bad())
                return cond;
        }
        else
        {
            /* No N-EVENT-REPORT-RQ. Check if this message is what we expected */
            if (response.CommandField != expectedResponse)
            {
                char buf1[256];
                sprintf(buf1, "DIMSE: Unexpected Response Command Field: 0x%x", static_cast<unsigned>(response.CommandField));
                return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);
            }
            T_DIMSE_DataSetType responseDataset = DIMSE_DATASET_NULL;
            DIC_US responseMessageID = 0;
            /** change request to response */
            switch (expectedResponse)
            {
                case DIMSE_N_GET_RSP:
                    responseDataset = response.msg.NGetRSP.DataSetType;
                    responseMessageID = response.msg.NGetRSP.MessageIDBeingRespondedTo;
                    m_lastStatusCode = response.msg.NGetRSP.DimseStatus;
                    break;
                case DIMSE_N_SET_RSP:
                    responseDataset = response.msg.NSetRSP.DataSetType;
                    responseMessageID = response.msg.NSetRSP.MessageIDBeingRespondedTo;
                    m_lastStatusCode = response.msg.NSetRSP.DimseStatus;
                    break;
                case DIMSE_N_ACTION_RSP:
                    responseDataset = response.msg.NActionRSP.DataSetType;
                    responseMessageID = response.msg.NActionRSP.MessageIDBeingRespondedTo;
                    m_lastStatusCode = response.msg.NSetRSP.DimseStatus;
                    break;
                case DIMSE_N_CREATE_RSP:
                    responseDataset = response.msg.NCreateRSP.DataSetType;
                    responseMessageID = response.msg.NCreateRSP.MessageIDBeingRespondedTo;
                    m_lastStatusCode = response.msg.NCreateRSP.DimseStatus;
                    break;
                case DIMSE_N_DELETE_RSP:
                    responseDataset = response.msg.NDeleteRSP.DataSetType;
                    responseMessageID = response.msg.NDeleteRSP.MessageIDBeingRespondedTo;
                    m_lastStatusCode = response.msg.NDeleteRSP.DimseStatus;
                    break;
                case DIMSE_N_EVENT_REPORT_RSP:
                    responseDataset = response.msg.NEventReportRSP.DataSetType;
                    responseMessageID = response.msg.NEventReportRSP.MessageIDBeingRespondedTo;
                    break;
                default:
                {
                    char buf1[256];
                    sprintf(
                        buf1, "DIMSE: Unexpected Response Command Field: 0x%x", static_cast<unsigned>(response.CommandField));
                    return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);
                }
                    /* break; */
            }
            if (responseMessageID != expectedMessageID)
            {
                char buf1[256];
                sprintf(buf1, "DIMSE: Unexpected Response Command Field: 0x%x", static_cast<unsigned>(response.CommandField));
                return makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);
            }
            rspDataset = NULL;
            if (responseDataset == DIMSE_DATASET_PRESENT)
            {
                cond = DIMSE_receiveDataSetInMemory(
                    m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_acse_timeout), &thisPresId, &rspDataset, NULL, NULL);
                if (cond.bad())
                    return cond;
            }
            dumpNMessage(response, rspDataset, false);
        }
    } while (response.CommandField == DIMSE_N_EVENT_REPORT_RQ);
    return EC_Normal;
}

bool scudcm::getPeerStatistics(uint64_t* bytesReceived, uint64_t* bytesSent)
{
    if (m_assoc && m_assoc->DULassociation)
    {
        DcmTransportConnection* transport = DUL_getTransportConnection(m_assoc->DULassociation);
        if (transport)
        {
            transport->getPeerStatistics(bytesReceived, bytesSent);
            return true;
        }
    }
    return false;
}


OFCondition scudcm::store(
    DcmDataset& dataSet, uint64_t fileSize, E_TransferSyntax ixfer, T_DIMSE_DetectedCancelParameters* cancelParameters)
/*
 * This function will read all the information from the given file,
 * figure out a corresponding presentation context which will be used
 * to transmit the information over the network to the SCP, and it
 * will finally initiate the transmission of all data to the SCP.
 *
 * Parameters:
 *   dataSet - [in] DcmDataset object
 */
{
    if (!m_assoc)
    {
        _somiLOG_ERR("No association");
        return DIMSE_BADDATA;
    }


    std::unique_ptr<somi::data::object> mo = std::make_unique<somi::data::object>(&dataSet);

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

    bool had_change_rep_failed = false;
    DIC_US msgId = m_assoc->nextMsgID++;
    T_ASC_PresentationContextID presId = 0;
    T_DIMSE_C_StoreRQ req;
    T_DIMSE_C_StoreRSP rsp;
    DIC_UI sopClass;
    DIC_UI sopInstance;
    DcmDataset* statusDetail = NULL;

    /* figure out which SOP class and SOP instance is encapsulated in the file */
    if (!DU_findSOPClassAndInstanceInDataSet(
            mo->getDset(), sopClass, sizeof(sopClass), sopInstance, sizeof(sopInstance), m_correctUIDPadding))
    {
        _somiLOG_ERR("No SOP Class & Instance UIDs");
        return DIMSE_BADDATA;
    }

    /* figure out which of the accepted presentation contexts should be used */
    DcmXfer filexfer(ixfer == EXS_Unknown ? mo->getDset()->getCurrentXfer() : ixfer);

    /* special case: if the file uses an unencapsulated transfer syntax (uncompressed
     * or deflated explicit VR) and we prefer deflated explicit VR, then try
     * to find a presentation context for deflated explicit VR first.
     */
    /*
    if (filexfer.isNotEncapsulated() &&
    opt_networkTransferSyntax == EXS_DeflatedLittleEndianExplicit)
    {
    filexfer = EXS_DeflatedLittleEndianExplicit;
    }
    */

    std::string fileTransferSyntax(filexfer.getXferID()), acceptedTransferSyntax;

    std::vector<std::pair<T_ASC_PresentationContextID, std::string>> presCtxs;

    cond = findAcceptedTransferSyntaxes(sopClass, fileTransferSyntax, presCtxs);

    if (cond.good())
    {
        // take most preferable syntax if available
        if (presCtxs.size())
        {
            std::string tempStr;

            for (const auto& n : presCtxs)
            {
                if (presId == 0 && fileTransferSyntax == n.second)
                {
                    // original syntax is always preferred if possible
                    presId = n.first;
                    acceptedTransferSyntax = fileTransferSyntax;
                    if (!debugLevelVerbosity())
                        break;
                }
                if (debugLevelVerbosity())
                {
                    if (!tempStr.empty())
                        tempStr += ", ";
                    tempStr += "<" + std::to_string(n.first) + ", " + n.second + ">";
                }
            }

            if (!presId)
            {
                // take first accepted
                presId = presCtxs.front().first;
                acceptedTransferSyntax = presCtxs.front().second;
            }

            if (debugLevelVerbosity())
            {
                _somiVLOG_DEBUG("Selected xfer syntax is <%d, %s> for [%s:%s] from the list of accepted %s",
                    static_cast<int>(presId),
                    acceptedTransferSyntax.c_str(),
                    sopClass,
                    fileTransferSyntax.c_str(),
                    tempStr.c_str());
            }
        }
    }
    else
    {
        _somiVLOG_ERR("Failed to select xfer syntax for [%s:%s], %s", sopClass, fileTransferSyntax.c_str(), cond.text());
    }

    if (acceptedTransferSyntax.length() == 0)
    {
        OFStringView modalityName = dcmSOPClassUIDToModality(sopClass);
        if (modalityName.empty())
            modalityName = "??";
        OFStringView sopClassName = dcmFindNameOfUID(sopClass, "????");
        _somiVLOG_ERR("No presentation context for: SOPClass=%s (%.*s) (%.*s) trSyntax=%s (%.*s)",
            sopClass,
            SOMI_FMT_SV(sopClassName),
            SOMI_FMT_SV(modalityName),
            fileTransferSyntax.c_str(),
            SOMI_FMT_SV(filexfer.getXferName()));
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;
    }

    DcmXfer netTransfer(acceptedTransferSyntax);

    /* if required, dump general information concerning transfer syntaxes */
    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO("Transfer Syntax: %.*s -> %.*s",
            SOMI_FMT_SV(dcmFindNameOfUID(fileTransferSyntax)),
            SOMI_FMT_SV(dcmFindNameOfUID(netTransfer.getXferID())));
    }

    if (filexfer.getXfer() != netTransfer.getXfer())
    {
        OFCondition error = EC_Normal;

        if (filexfer.isPixelDataCompressed())
        {
            if (netTransfer.isPixelDataCompressed())
            {
                error = mo->getDset()->chooseRepresentation(EXS_LittleEndianExplicit, NULL);
                if (error.good())
                {
                    DcmRepresentationParameter* params = getCodecRepParams(netTransfer.getXfer());

                    error = mo->getDset()->chooseRepresentation(netTransfer.getXfer(), params);
                    if (params)
                        delete params;
                }
            }
            else
            {
                error = mo->getDset()->chooseRepresentation(netTransfer.getXfer(), NULL);
            }
        }
        else
        {
            if (netTransfer.isPixelDataCompressed())
            {
                DcmRepresentationParameter* params = getCodecRepParams(netTransfer.getXfer());

                error = mo->getDset()->chooseRepresentation(netTransfer.getXfer(), params);
                if (params)
                    delete params;
            }
        }

        if (error.bad())
        {
            _somiVLOG_ERR("Unable to change object representation (%s) SOP(%s) UID (%s) %.*s -> %.*s",
                error.text(),
                sopClass,
                sopInstance,
                SOMI_FMT_SV(filexfer.getXferName()),
                SOMI_FMT_SV(netTransfer.getXferName()));
            //			if (error == EC_CannotChangeRepresentation)
            //				_somiVLOG_ERR("Input transfer syntax %s not supported", << original_xfer.getXferName());
            had_change_rep_failed = true;
        }
    }

    /* prepare the transmission of data */
    memset(reinterpret_cast<char*>(&req), 0, sizeof(req));
    req.MessageID = msgId;
    OFStandard::strlcpy(req.AffectedSOPClassUID, sopClass, sizeof(req.AffectedSOPClassUID));
    OFStandard::strlcpy(req.AffectedSOPInstanceUID, sopInstance, sizeof(req.AffectedSOPInstanceUID));
    req.DataSetType = DIMSE_DATASET_PRESENT;
    req.Priority = DIMSE_PRIORITY_MEDIUM;

    if (m_bHasMoveOriginatorAE)
    {
        OFStandard::strlcpy(
            req.MoveOriginatorApplicationEntityTitle, m_strMoveOriginatorAE, sizeof(req.MoveOriginatorApplicationEntityTitle));
        req.opts |= O_STORE_MOVEORIGINATORAETITLE;
    }
    if (m_bHasMoveOriginatorID)
    {
        req.MoveOriginatorID = m_nMoveOriginatorID;
        req.opts |= O_STORE_MOVEORIGINATORID;
    }

    /* if required, dump some more general information */
    if (infoLevelVerbosity())
    {
        _somiVLOG_INFO("Store SCU RQ: MsgID %d, (%.*s)", msgId, SOMI_FMT_SV(dcmSOPClassUIDToModality(sopClass)));

        std::string temp_str;
        _somiLOG_INFO(DIMSE_dumpMessage(temp_str, req, DIMSE_OUTGOING, mo->getDset(), presId).c_str());
    }

    /* finally conduct transmission of data */
    cond = DIMSE_storeUser(m_assoc,
        presId,
        &req,
        NULL,
        mo->getDset(),
        progressCallback,
        this,
        DIMSE_NONBLOCKING,
        static_cast<int>(m_acse_timeout),
        &rsp,
        &statusDetail,
        cancelParameters,
        static_cast<long>(fileSize));

    /*
     * If store command completed normally, with a status
     * of success or some warning then the image was accepted.
     */
    if (cond.good())
    {
        if (rsp.DimseStatus == STATUS_Success)
        {
            //        unsuccessfulStoreEncountered = false;
        }
        else if (DICOM_WARNING_STATUS(rsp.DimseStatus))
        {
            _somiVLOG_WARN("Store SCU: Store Warning: Response Status: %s", DU_cstoreStatusString(rsp.DimseStatus));
        }
        else
        {
            std::string tmp_str;
            somi::strutil::format(
                tmp_str, 1024, "Store SCU: Store Failed: Response Status: %s", DU_cstoreStatusString(rsp.DimseStatus));
            _somiLOG_ERR(tmp_str);
            cond = makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, tmp_str.c_str());
        }

        /* dump some more general information */
        if (infoLevelVerbosity())
        {
            std::string temp_str;
            _somiLOG_INFO(DIMSE_dumpMessage(temp_str, rsp, DIMSE_INCOMING).c_str());
        }
    }
    else
    {
        std::string temp_str;
        _somiVLOG_ERR("storeSCU: Store Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
    }

    /* remember the response's status for later transmissions of data */
    m_lastStatusCode = rsp.DimseStatus;

    /* dump status detail information if there is some */
    if (statusDetail != NULL)
    {
        if (infoLevelVerbosity())
        {
            std::ostringstream logstr;
            statusDetail->print(logstr);
            _somiVLOG_INFO("  Status Detail:\n%s", logstr.str().c_str());
        }
        delete statusDetail;
    }

    if (cond.bad() && had_change_rep_failed)
    {
        cond = EC_CannotChangeRepresentation;
    }
    /* return */
    return cond;
}

unsigned int scudcm::getTheirMaxPDUReceiveSize() const
{
    return m_params ? static_cast<unsigned int>(m_params->theirMaxPDUReceiveSize) : 0;
}

std::string scudcm::getTheirImplementationVersionName() const
{
    return m_params ? std::string(m_params->theirImplementationVersionName, sizeof(m_params->theirImplementationVersionName))
                    : "";
}

std::string scudcm::getTheirImplementationClassUID() const
{
    return m_params ? std::string(m_params->theirImplementationClassUID, sizeof(m_params->theirImplementationClassUID)) : "";
}

std::string scudcm::getApplicationContextName() const
{
    return m_params
        ? std::string(m_params->DULparams.applicationContextName, sizeof(m_params->DULparams.applicationContextName))
        : "";
}

std::string scudcm::getRespondingAPTitle() const
{
    return m_params ? std::string(m_params->DULparams.respondingAPTitle, sizeof(m_params->DULparams.respondingAPTitle)) : "";
}

}
}