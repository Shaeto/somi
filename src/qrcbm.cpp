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
#include <somi/qrcbm.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmnet/diutil.h>
#include <somi/dcmqrdbs.h>
#include <somi/dcmqrdba.h>
#include <somi/globals.h>
#include <somi/remoteaes.h>
#include <somi/aes.h>
#include <somi/dicom/somitag.h>
#include <somi/dataobj.h>
#include <somi/automan.h>
#include <somi/proxies.h>
#include <somi/proxyman.h>
#include <somi/data/sequence.h>
#include <somi/invocable.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dicom.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <somi/config.h>
#include <somi/dicom/scu.h>
#include <somi/incoming.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/properties/aeremoteentry.h>
#include <somi/properties/index.h>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

BEGIN_EXTERN_C
END_EXTERN_C

/// invalid peer for move operation
makeOFConditionConst(APPE_INVALIDPEER, 1024, 1, OF_error, "qrdb: invalid peer for move operation");
const OFCondition APP_INVALIDPEER(APPE_INVALIDPEER);

namespace somi
{

namespace qrcbm
{

QRDataProvider::QRDataProvider(DcmQueryRetrieveDatabaseHandle& dbQR) : m_proxyMode(false), m_pos(0), m_dbQR(dbQR)
{
}

// поиск записей
OFCondition QRDataProvider::find(const somi::net::DicomSession& session,
    const T_DIMSE_C_MoveRQ& request,
    const somi::data::object& dataset,
    std::unordered_map<std::string, std::unordered_map<std::string, int>>& transferSyntaxes,
    DcmQueryRetrieveDatabaseStatus& status)
{
    // проверка наличия данные для запроса
    DcmDataset* dset = dataset.getDset();
    if (dset == nullptr)
    {
        status.setStatus(STATUS_MOVE_Failed_UnableToProcess);
        return EC_IllegalParameter;
    }

    OFCondition cond;
    // переменная для хранения индекса правила проксирования
    SomiProxyManager::index_type pentry;
    // производим поиск в БД - внешней или внутренней СОМИ

    // запрашиваем информацию о наличии подходящего правила проксирования
    if (getProxyManager()->isProxyRequest(request.AffectedSOPClassUID, session, dataset, pentry))
    {
        // нашлось
        m_proxyMode = true;

        // switch logs to proxy log storage
        getProxyManager()->chainLog(this);

        /* start the proxy search */
        _somiVLOG_INFO("PROXY: Move SCP Request Identifiers:\n%s", dataset.toString().c_str());

        // ящик получения данных от прокси
        m_box = std::make_shared<SomiCMoveSynchronizedCallbackPostBox>();

        // формируем уникальный идентификатор для MOVE запроса, если он понадобится прокси
        DIC_US moveID = static_cast<DIC_US>(somi::data::getSequences()->getValue("proxy-move-id"));

        // запрашиваем начало процедуры проксирования запроса
        cond = getProxyRequestManager()->proxyMoveRequest(
            pentry, m_box, moveID, request.AffectedSOPClassUID, request.Priority, session, *dset);
        if (cond.bad())
        {
            status.setStatus(STATUS_MOVE_Failed_UnableToProcess);
            _somiVLOG_ERR("moveSCP: Proxy: %s", cond.text());
            return cond;
        }
    }
    else
    {
        /* start the database search */
        cond = m_dbQR.startMoveRequest(
            request.AffectedSOPClassUID, *dset, &status, &transferSyntaxes, getAES()->get_aeDefaultMaxNumStudiesInFindResult());
        if (cond.bad())
        {
            _somiVLOG_ERR("moveSCP: Database: startMoveRequest Failed (%s):", DU_cmoveStatusString(status.status()));
            status.setStatus(STATUS_MOVE_Failed_UnableToProcess);
            return cond;
        }
    }
    return EC_Normal;
}

// загрузка записей из готового их списка
OFCondition QRDataProvider::set(std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> list)
{
    if (list == nullptr)
        return EC_IllegalParameter;

    m_pos = 0;
    m_list = std::move(list);

    return EC_Normal;
}

// получение следующей записи
OFCondition QRDataProvider::next(somi::net::DicomSession& sopSession,
    std::string& SOPClassUID,
    std::string& SOPInstanceUID,
    std::string& TransferSyntaxUID,
    std::string& imageFileName,
    bool& removeFileFlag,
    unsigned int& nRemaining,
    DcmQueryRetrieveDatabaseStatus& status)
{
    removeFileFlag = false;

    if (m_list.get() != nullptr)
    {
        // данные уже загружены полностью
        if (m_pos >= m_list->size())
        {
            // записей больше нет
            status.setStatus(STATUS_Success);
            nRemaining = 0;
        }
        else
        {
            DcmDataset* dset = (*m_list)[m_pos++]->getDset();
            nRemaining = static_cast<unsigned int>(m_list->size() - m_pos);
            if (dset != nullptr)
            {
                // копируем данные из полей сформированных сценарием автоматизации
                dset->findAndGetOFString(DCM_SOPClassUID, SOPClassUID);
                dset->findAndGetOFString(DCM_SOPInstanceUID, SOPInstanceUID);
                dset->findAndGetOFString(DCM_TransferSyntaxUID, TransferSyntaxUID);
                dset->findAndGetOFString(DCM_FileAccessURI, imageFileName);

                std::string SourcePresentationAddress, ReceivingPresentationAddress;
                dset->findAndGetOFString(DCM_SourcePresentationAddress, SourcePresentationAddress);
                dset->findAndGetOFString(DCM_ReceivingPresentationAddress, ReceivingPresentationAddress);

                Uint64 cid = 0;
                dset->findAndGetUint64(DCM_SomiConnectionID, cid);

                sopSession = somi::net::DicomSession(
                    cid, somi::net::Address(SourcePresentationAddress), somi::net::Address(ReceivingPresentationAddress));
            }
            else
            {
                // считаем что записей больше нет
                status.setStatus(STATUS_Success);
            }
        }
        return EC_Normal;
    }

    if (m_proxyMode)
    {
        if (!m_box->getNextObject(
                120, sopSession, SOPClassUID, TransferSyntaxUID, SOPInstanceUID, imageFileName, removeFileFlag, nRemaining))
        {
            // за указанное время данных не поступило
#if 0
            if (!m_box->finished() && !m_box->cancelled())
            {
                status.setStatus(STATUS_Pending);
                if (!nRemaining)
                    nRemaining++;
            }
#endif
            status.setStatus(STATUS_Success);
        }

        return EC_Normal;
    }

    // запрашиваем БД
    somi::net::DicomSession objectSession;
    OFCondition cond = m_dbQR.nextMoveResponse(
        objectSession, SOPClassUID, TransferSyntaxUID, SOPInstanceUID, imageFileName, &nRemaining, &status);

    if (cond.bad())
    {
        _somiVLOG_ERR("moveSCP: Database: nextMoveResponse Failed (%s):", DU_cmoveStatusString(status.status()));
        return cond;
    }

    return EC_Normal;
}

void QRDataProvider::cancel(DcmQueryRetrieveDatabaseStatus& status)
{
    if (m_proxyMode)
    {
        if (m_box)
            m_box->cancel();
    }
    else
    {
        m_dbQR.cancelMoveRequest(&status);
    }
    status = STATUS_MOVE_Cancel_SubOperationsTerminatedDueToCancelIndication;
}

QRData::~QRData()
{
    closeSubAssociation();
}

void QRData::callbackHandler(
    /* in */
    bool cancelled,
    T_DIMSE_C_MoveRQ* request,
    DcmDataset* requestIdentifiers,
    int responseCount,
    /* out */
    T_DIMSE_C_MoveRSP* response,
    DcmDataset** stDetail,
    DcmDataset** responseIdentifiers)
{
    DcmQueryRetrieveDatabaseStatus dbStatus(STATUS_Pending);

    // исполнитель кода очистки состояния функции на выходе
    somi::scope_guard scope_guard(
        [this, &dbStatus, &stDetail, responseCount, &response, &responseIdentifiers]()
        {
            /* cleanup code here */

            /* set response status */
            response->DimseStatus = dbStatus.status();
            *stDetail = dbStatus.extractStatusDetail();

            response->NumberOfRemainingSubOperations = static_cast<DIC_US>(nRemaining);
            response->NumberOfCompletedSubOperations = static_cast<DIC_US>(nCompleted);
            response->NumberOfFailedSubOperations = static_cast<DIC_US>(nFailed);
            response->NumberOfWarningSubOperations = static_cast<DIC_US>(nWarning);


            if (infoLevelVerbosity())
            {
                _somiVLOG_INFO("Move SCP Response %d [status: %s]", responseCount, DU_cfindStatusString(dbStatus.status()));

                std::string temp_str;

                DIMSE_dumpMessage(temp_str, *response, DIMSE_INCOMING);
                if (DICOM_PENDING_STATUS(dbStatus.status()) && (responseIdentifiers != nullptr)
                    && (*responseIdentifiers != nullptr))
                {
                    std::stringstream stream;
                    stream << "Move SCP Response Identifiers: ";
                    stream << DcmObject::PrintHelper(**responseIdentifiers, DCMTypes::PF_shortenLongTagValues);
                    temp_str += stream.str();
                }
                if (*stDetail)
                {
                    std::stringstream stream;
                    stream << "Status detail: ";
                    stream << DcmObject::PrintHelper(**stDetail, DCMTypes::PF_shortenLongTagValues);
                    temp_str += stream.str();
                }

                _somiLOG_INFO(temp_str);
            }
        });

    if (!request || !requestIdentifiers)
    {
        dbStatus.setStatus(STATUS_MOVE_Failed_UnableToProcess);
        return;
    }

    if (responseCount == 1)
    {
        /* start the database search */
        if (infoLevelVerbosity())
        {
            std::ostringstream logstr;
            requestIdentifiers->print(logstr);
            _somiVLOG_INFO("Move SCP Request Identifiers:\n%s", logstr.str().c_str());
        }
    }

    if (!hasAccessPermissions)
    {
        dbStatus.setStatus(STATUS_MOVE_Failed_UnableToProcess);
        dbStatus.putErrorComments("Access Denied.");

        _somiLOG_ERR("moveSCP: Request Failed (Access Denied)");
        return;
    }

    if (responseCount == 1)
    {
        // фаза опроса источников данных

        // данные запроса
        std::unique_ptr<somi::data::object> reqmo = std::make_unique<somi::data::object>(requestIdentifiers);
        reqmo->setNetworkParams(m_session);

        // запрашиваем сценарии на событие запроса у системы автоматизации
        somi::automation::Manager::EventInDICOMListRequestContext req_ctx(std::move(reqmo));
        bool req_scn_processed = false;
        OFCondition cond = getAutomationManager()->eventInDICOMCMoveRequest(
            m_session.callingAddress(), m_session.calledAddress(), req_ctx, req_scn_processed, this);

        if (cond.bad())
        {
            // исполнение завершилось неудачей
            dbStatus.setStatus(STATUS_MOVE_Failed_UnableToProcess);
            dbStatus.putErrorComments(cond.text());
            _somiVLOG_WARN("C-Move request transformation failed: %s", cond.text());
            return;
        }

        // забираем обратно данные запроса
        reqmo = std::move(req_ctx.dataset);

        if (req_scn_processed)
        {
            // проверяем сформирован ли результирующий список (опция)
            if (req_ctx.list != nullptr)
            {
                _somiVLOG_INFO("C-Move request scenario generated response containing list of %u records",
                    static_cast<unsigned int>(req_ctx.list->size()));

                // сценарий вернул список, отдадим клиенту его
                if (m_provider.set(std::move(req_ctx.list)).bad())
                {
                    dbStatus.setStatus(STATUS_MOVE_Failed_UnableToProcess);
                    return;
                }
            }
            if (req_ctx.DIMSE_Status.has_value())
            {
                // сценарий установил DIMSE Status
                dbStatus.setStatus(req_ctx.DIMSE_Status.value());
                _somiVLOG_INFO("C-Move request scenario changed DIMSE status to %04X",
                    static_cast<unsigned int>(req_ctx.DIMSE_Status.value()));
            }
            if (req_ctx.DIMSE_Details.has_value())
            {
                // сценарий установил DIMSE Error Comments
                dbStatus.putErrorComments(req_ctx.DIMSE_Details.value());
            }
            _somiLOG_WARN("C-Move request is transformated!");
            std::string temp_str;
            _somiVLOG_INFO("Transformated Move Request:\n%s",
                DIMSE_dumpMessage(temp_str, *request, DIMSE_INCOMING, (reqmo == nullptr) ? nullptr : reqmo->getDset()).c_str());
        }

        if (reqmo == nullptr)
        {
            // без запроса мы продолжать не можем
            _somiLOG_WARN("Request dataset was deleted by automation scnenarious, can not continue");
            if (DICOM_PENDING_STATUS(dbStatus.status()))
                dbStatus.setStatus(STATUS_MOVE_Failed_UnableToProcess);
            return;
        }

        if (reqmo->rejected())
        {
            // вызван dicom:reject()
            _somiLOG_WARN("Request dataset was rejected by automation scnenarious, can not continue");
            if (DICOM_PENDING_STATUS(dbStatus.status()))
                dbStatus.setStatus(STATUS_MOVE_Failed_UnableToProcess);
            return;
        }

        // мы всё еще в статусе продолжения операции поиска ?
        if (DICOM_PENDING_STATUS(dbStatus.status()))
        {
            // автоматизация нам подготовила список ?
            if (m_provider.getList().get() == nullptr)
            {
                // нет, производим поиск
                cond = m_provider.find(m_session, *request, *reqmo, m_transferSyntaxes, dbStatus);
                if (cond.bad())
                {
                    _somiVLOG_WARN("Failed to start search: %s", cond.text());
                    dbStatus.setStatus(STATUS_MOVE_Failed_UnableToProcess);
                    return;
                }
            }
        }
    }

    /* only cancel if we have pending status */
    if (cancelled && dbStatus.status() == STATUS_Pending)
    {
        m_provider.cancel(dbStatus);
    }

    if (dbStatus.status() == STATUS_Pending)
    {
        moveNextImage(dbStatus);
    }

    if (dbStatus.status() != STATUS_Pending)
    {
        /*
         * Tear down sub-association (if it exists).
         */
        closeSubAssociation();

        /*
         * Need to adjust the final status if any sub-operations failed or
         * had warnings
         */
        if (nFailed > 0 || nWarning > 0)
        {
            dbStatus.setStatus(STATUS_MOVE_Warning_SubOperationsCompleteOneOrMoreFailures);
        }
        /*
         * if all the sub-operations failed then we need to generate a failed or refused status.
         * cf. DICOM part 4, C.4.2.3.1
         * we choose to generate a "Refused - Out of Resources - Unable to perform suboperations" status.
         */
        if ((nFailed > 0) && ((nCompleted + nWarning) == 0))
        {
            dbStatus.setStatus(STATUS_MOVE_Refused_OutOfResourcesSubOperations);
        }
    }

    if (dbStatus.status() != STATUS_Success && dbStatus.status() != STATUS_Pending)
    {
        /*
         * May only include response identifiers if not Success
         * and not Pending
         */
        buildFailedInstanceList(responseIdentifiers);
    }
}

void QRData::addFailedUIDInstance(const std::string& sopInstance)
{
    if (failedUIDs.length())
        failedUIDs += "\\";

    failedUIDs += sopInstance;
}

OFCondition QRData::performMoveSubOp(const somi::net::DicomSession& sopSession,
    [[maybe_unused]] const std::string& sopClass,
    const std::string& sopInstance,
    const std::string& fname)
{
    uint64_t fileSize = 0;
    OFCondition cond;

    if (!m_subSCU)
    {
        _somiLOG_ERR("Move sub association was not initialized");
        return EC_MemoryExhausted;
    }

    m_subSCU->setAutomationParams(sopSession.callingAddress(), sopSession.calledAddress());

    cond = m_subSCU->storeFile(fname, &fileSize);

    if (cond.good())
    {
        DIC_US status = m_subSCU->getLastStatusCode();

        if (infoLevelVerbosity())
        {
            _somiVLOG_INFO("Move SCP: Received Store SCU RSP [Status=%s]", DU_cstoreStatusString(status));
        }
        if (status == STATUS_Success)
        {
            /* everything ok */
            nCompleted++;
            if (m_aeicProgressStatus.has_value())
            {
                getIncomingCallManager()->updateExpectedData(*m_aeicProgressStatus, fileSize, false);
                getIncomingCallManager()->updateProcessedData(*m_aeicProgressStatus, fileSize, false);
                getIncomingCallManager()->updateProcessedObjects(*m_aeicProgressStatus, 1, true);
            }
        }
        else if (DICOM_WARNING_STATUS(status))
        {
            /* a warning status message */
            nWarning++;
            _somiVLOG_ERR("Move SCP: Store Waring: Response Status: %s", DU_cstoreStatusString(status));
            if (m_aeicProgressStatus.has_value())
            {
                getIncomingCallManager()->updateExpectedData(*m_aeicProgressStatus, fileSize, false);
                getIncomingCallManager()->updateProcessedData(*m_aeicProgressStatus, fileSize, false);
                getIncomingCallManager()->updateProcessedObjects(*m_aeicProgressStatus, 1, true);
            }
        }
        else
        {
            nFailed++;
            addFailedUIDInstance(sopInstance);
            /* print a status message */
            _somiVLOG_ERR("Move SCP: Store Failed: Response Status: %s", DU_cstoreStatusString(status));
        }
    }
    else
    {
        nFailed++;
        addFailedUIDInstance(sopInstance);

        std::string temp_str;
        _somiVLOG_ERR("Move SCP: Store Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
    }
    return cond;
}

OFCondition QRData::buildSubAssociation([[maybe_unused]] const std::string& firstObjFilePath,
    const std::unordered_map<std::string, std::unordered_map<std::string, int>>& syntaxes)
{
    if (assocStarted)
        return EC_Normal;

    std::string subCallingHost = ourInterface, subCallingAE = m_session.calledAE(), subCalledHost, subCalledAE = dstAETitle;

    // try to restrict Move destination host if Move Destination AE == calling device AE
    if (subCalledAE == m_session.callingAE())
    {
        // force destination address to calling device address
        subCalledHost = m_session.callingHost();
    }

    int subCallingPort = -1, subCalledPort = -1;

    OFCondition cond = getMoveDestination(m_session.callingHost(),
        m_session.callingAE(),
        somi::net::Address(somi::net::Scheme::Type::any, subCallingHost, subCallingPort, subCallingAE),
        somi::net::Address(somi::net::Scheme::Type::any, subCalledHost, subCalledPort, subCalledAE),
        m_subSCU,
        m_allow_renegotiation_alg);

    if (cond.bad())
        return APP_INVALIDPEER;

    // copy connection id from scu object, we need this for chained logging
    setLogChainId(m_subSCU->getLogChainId());
    chainLog(m_subSCU.get());

    m_subSCU->setMoveOriginatorApplicationEntityTitle(m_session.callingAE().c_str());
    m_subSCU->setMoveOriginatorID(m_session.msgId());

    _somiVLOG_WARN(
        "Initializing sub-association to C-MOVE destination device (Move Originator AE: %s, Move Originator ID: %u), inherit CID",
        m_session.callingAE().c_str(),
        static_cast<unsigned int>(m_session.msgId()));

    cond = m_subSCU->createAssociation();
    if (cond.bad())
    {
        _somiVLOG_ERR(
            "Failed to create sub-association back to C-MOVE requestor (Move Originator AE: %s, Move Originator ID: %u), %s",
            m_session.callingAE().c_str(),
            static_cast<unsigned int>(m_session.msgId()),
            cond.text());
        return cond;
    }

    if (m_allow_renegotiation_alg)
    {
        if (syntaxes.empty())
        {
            // add all supported sop classes
            std::unordered_map<std::string, std::unordered_map<std::string, int>> sops;

            for (int classIndex = 0; classIndex < numberOfDcmLongSCUStorageSOPClassUIDs; classIndex++)
            {
                sops[std::string(dcmLongSCUStorageSOPClassUIDs[classIndex])] = {};
            }

            cond = m_subSCU->createPresentationContexts(
                m_session, sops, ASC_SC_ROLE_DEFAULT, !getAES()->get_aeDefaultAcceptUnknownSOPClasses());
        }
        else
            cond = m_subSCU->createPresentationContexts(
                m_session, syntaxes, ASC_SC_ROLE_DEFAULT, !getAES()->get_aeDefaultAcceptUnknownSOPClasses());
    }
    else
    {
        // add all supported sop classes
        std::unordered_map<std::string, std::unordered_map<std::string, int>> sops;

        for (int classIndex = 0; classIndex < numberOfDcmLongSCUStorageSOPClassUIDs; classIndex++)
        {
            sops[std::string(dcmLongSCUStorageSOPClassUIDs[classIndex])] = {};
        }

        cond = m_subSCU->createPresentationContexts(
            m_session, sops, ASC_SC_ROLE_DEFAULT, !getAES()->get_aeDefaultAcceptUnknownSOPClasses());
    }

    if (cond.bad())
    {
        std::string temp_str;
        _somiVLOG_ERR("Unable to create presentation contexts: %s", DimseCondition::dump(temp_str, cond).c_str());
        return cond;
    }

    if (cond.good())
    {
        /* create association */
        cond = m_subSCU->requestAssociation();
    }

    if (cond.good())
    {
        assocStarted = true;
    }
    else
    {
        _somiVLOG_ERR(
            "Failed to request sub-association back to C-MOVE requestor (Move Originator AE: %s, Move Originator ID: %u), %s",
            m_session.callingAE().c_str(),
            static_cast<unsigned int>(m_session.msgId()),
            cond.text());
    }
    return cond;
}

OFCondition QRData::closeSubAssociation()
{
    assocStarted = false;
    if (!m_subSCU)
        return EC_Normal;

    _somiVLOG_WARN("Closing C-MOVE sub-association (Move Originator AE: %s, Move Originator ID: %u)",
        m_session.callingAE().c_str(),
        static_cast<unsigned int>(m_session.msgId()));

    m_subSCU.reset();
    m_allow_renegotiation_alg = true;

    return EC_Normal;
}

OFCondition QRData::moveNextImage(DcmQueryRetrieveDatabaseStatus& dbStatus)
{
    std::string subImgSOPClass;       /* sub-operation image SOP Class */
    std::string subImgSOPInstance;    /* sub-operation image SOP Instance */
    std::string subImgTransferSyntax; /* sub-operation image SOP Transfer Syntax */
    std::string subImgFileName;       /* sub-operation image file */

    bool removeFileFlag = false;
    somi::net::DicomSession objectSession;

    // запрашиваем следующий объект для передачи клиенту
    OFCondition cond = m_provider.next(objectSession,
        subImgSOPClass,
        subImgSOPInstance,
        subImgTransferSyntax,
        subImgFileName,
        removeFileFlag,
        nRemaining,
        dbStatus);
    if (cond.bad())
    {
        // не получилось
        if (dbStatus.status() == STATUS_Pending)
        {
            // ставим статус завершения
            dbStatus.setStatus(STATUS_MOVE_Failed_UnableToProcess);
        }

        _somiVLOG_ERR("moveSCP: Database: nextMoveResponse Failed (%s):", DU_cmoveStatusString(dbStatus.status()));
        return cond;
    }

    // проверяем нужно ли переустанавливать соединение, это необходимо если у нас на руках
    // новый класс данных о котором не было договоренностей с принимающей стороной

    bool has_new_sopxfr = false;

    auto sopItem = m_transferSyntaxes.find(subImgSOPClass);

    if (sopItem == m_transferSyntaxes.end())
    {
        // found new sop class
        m_transferSyntaxes[subImgSOPClass] = { { subImgTransferSyntax, 1 } };

        has_new_sopxfr = true;
    }
    else
    {
        if (sopItem->second.find(subImgTransferSyntax) == sopItem->second.end())
        {
            // found new transfer syntax for this sop class
            sopItem->second[subImgTransferSyntax] = 1;

            has_new_sopxfr = true;
        }
    }

    // если есть новый класс данных закрываем активное соединение
    if (assocStarted && has_new_sopxfr && m_allow_renegotiation_alg)
    {
        // time to close sub-association to force re-connection
        closeSubAssociation();
    }

    if (dbStatus.status() == STATUS_Pending && !failAllSubOperations && !assocStarted)
    {
        /* If we are going to be performing sub-operations, build
         * a new association to the move destination.
         */
        cond = buildSubAssociation(subImgFileName, m_transferSyntaxes);
        if (cond == APP_INVALIDPEER)
        {
            dbStatus.setStatus(STATUS_MOVE_Failed_MoveDestinationUnknown);
        }
        else if (cond.bad())
        {
            /* failed to build association, must fail move */
            failAllSubOperations = true;
        }
    }

    if (dbStatus.status() == STATUS_Pending)
    {
        if (failAllSubOperations)
        {
            _somiVLOG_INFO("mark object as FAILED (failAllSubOperations), %s:%s to %s:%s",
                subImgSOPInstance.c_str(),
                subImgFileName.c_str(),
                m_session.callingAE().c_str(),
                m_session.callingHost().c_str());
            nFailed++;
            addFailedUIDInstance(subImgSOPInstance);
        }
        else if (assocStarted)
        {
            /* perform sub-op */
            cond = performMoveSubOp(objectSession, subImgSOPClass, subImgSOPInstance, subImgFileName);
            if (cond != EC_Normal)
            {
                std::string temp_str;
                _somiVLOG_ERR("moveSCP: Move Sub-Op Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
            }
        }
    }

    return EC_Normal;
}

void QRData::buildFailedInstanceList(DcmDataset** rspIds)
{
    if (failedUIDs.length())
    {
        *rspIds = new DcmDataset();
        bool ok = DU_putStringDOElement(*rspIds, DCM_FailedSOPInstanceUIDList, failedUIDs.c_str());
        if (!ok)
        {
            _somiLOG_ERR("moveSCP: failed to build DCM_FailedSOPInstanceUIDList");
        }
        failedUIDs.clear();
    }
}

OFCondition QRData::getMoveDestination(const std::string& origPeer,
    const std::string& origAE,
    somi::net::Address callingAddress,
    somi::net::Address calledAddress,
    std::unique_ptr<somi::dicom::scu>& scu,
    bool& allow_renegotiation_alg)
{
    OFCondition cond;
    /*
     * This routine enforces RSNA'93 Demo Requirements regarding
     * the destination of move commands.
     *
     */
    if (m_restrictMoveToSameAE)
    {
        /* AE Titles the same ? */
        if (!calledAddress.path().matches(origAE))
        {
            if (infoLevelVerbosity())
            {
                _somiVLOG_ERR("mapMoveDestination: strictMove Reqs: '%s' != '%s'",
                    origAE.c_str(),
                    calledAddress.path().toString().c_str());
            }
            return EC_IllegalParameter;
        }
    }

    allow_renegotiation_alg = getAES()->get_aeDefaultRemoteCMoveStoreSyntaxRenegotiation();

    if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kAnySchemaSameAE_HostOrPort,
            calledAddress,
            [&calledAddress, &allow_renegotiation_alg](const auto&, const auto& entry)
            {
                calledAddress = entry.address;
                switch (entry.cmoveStoreSyntaxNegotiation)
                {
                    case somi::props::AeRemoteEntry::CmoveStoreSyntaxNegotiation::kOnce:
                        allow_renegotiation_alg = false;
                        break;
                    case somi::props::AeRemoteEntry::CmoveStoreSyntaxNegotiation::kRenegotiate:
                        allow_renegotiation_alg = true;
                        break;
                    default:
                        break;
                }
            }))
    {
        _somiVLOG_ERR("mapMoveDestination: unknown AE: '%s'", calledAddress.toString().c_str());
        return EC_IllegalParameter;
    }

    _somiVLOG_INFO("C-Move destination device - %s", calledAddress.toString().c_str());

    if (m_restrictMoveToSameHost)
    {
        /* hosts the same ? */
        if (!calledAddress.host().matches(somi::net::Host(origPeer)))
        {
            if (infoLevelVerbosity())
            {
                _somiVLOG_INFO("mapMoveDestination: different hosts: '%s', '%s'",
                    origPeer.c_str(),
                    calledAddress.path().toString().c_str());
            }
            return EC_IllegalParameter;
        }
    }

    cond
        = getAES()->getRemoteAEManager()->openSCU(SomiAeRemoteManager::MatchType::kFull, callingAddress, calledAddress, scu, 0);

    if (cond.bad())
    {
        _somiVLOG_ERR("Can't create DICOM SCU object for remote AE %s, %s", calledAddress.toString().c_str(), cond.text());
        if (scu)
        {
            scu.reset();
        }
    }

    return cond;
}

}
}