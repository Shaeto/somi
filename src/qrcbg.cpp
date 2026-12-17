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
#include <somi/qrcbg.h>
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
#include <somi/invocable.h>
#include <somi/data/sequence.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dicom.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <somi/config.h>
#include <somi/dicom/scu.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/properties/index.h>
#include <somi/utils/fmt.h>
#include <cstdint>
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

namespace qrcbg
{

QRDataProvider::QRDataProvider(DcmQueryRetrieveDatabaseHandle& dbQR) : m_proxyMode(false), m_pos(0), m_dbQR(dbQR)
{
}

// поиск записей
OFCondition QRDataProvider::find(const somi::net::DicomSession& session,
    const T_DIMSE_C_GetRQ& request,
    const somi::data::object& dataset,
    std::unordered_map<std::string, std::unordered_map<std::string, int>>& transferSyntaxes,
    DcmQueryRetrieveDatabaseStatus& status)
{
    // проверка наличия данные для запроса
    DcmDataset* dset = dataset.getDset();
    if (dset == nullptr)
    {
        status.setStatus(STATUS_GET_Failed_UnableToProcess);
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
            status.setStatus(STATUS_GET_Failed_UnableToProcess);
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
            _somiVLOG_ERR("getSCP: Database: startMoveRequest Failed (%s):", DU_cgetStatusString(status.status()));
            status.setStatus(STATUS_GET_Failed_UnableToProcess);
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
        _somiVLOG_ERR("moveSCP: Database: nextMoveResponse Failed (%s):", DU_cgetStatusString(status.status()));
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
    status = STATUS_GET_Cancel_SubOperationsTerminatedDueToCancelIndication;
}

QRData::~QRData()
{
}

void QRData::callbackHandler(
    /* in */
    bool cancelled,
    T_DIMSE_C_GetRQ* request,
    DcmDataset* requestIdentifiers,
    int responseCount,
    /* out */
    T_DIMSE_C_GetRSP* response,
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
        dbStatus.setStatus(STATUS_GET_Failed_UnableToProcess);
        return;
    }

    OFCondition cond = EC_Normal;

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
        dbStatus.setStatus(STATUS_GET_Failed_UnableToProcess);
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
        cond = getAutomationManager()->eventInDICOMCGetRequest(
            m_session.callingAddress(), m_session.calledAddress(), req_ctx, req_scn_processed, this);

        if (cond.bad())
        {
            // исполнение завершилось неудачей
            dbStatus.setStatus(STATUS_GET_Failed_UnableToProcess);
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
                    dbStatus.setStatus(STATUS_GET_Failed_UnableToProcess);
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
                dbStatus.setStatus(STATUS_GET_Failed_UnableToProcess);
            return;
        }

        if (reqmo->rejected())
        {
            // вызван dicom:reject()
            _somiLOG_WARN("Request dataset was rejected by automation scnenarious, can not continue");
            if (DICOM_PENDING_STATUS(dbStatus.status()))
                dbStatus.setStatus(STATUS_GET_Failed_UnableToProcess);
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
                    dbStatus.setStatus(STATUS_GET_Failed_UnableToProcess);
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
        getNextImage(dbStatus);
    }

    if (dbStatus.status() != STATUS_Pending)
    {
        /*
         * Need to adjust the final status if any sub-operations failed or
         * had warnings
         */
        if (nFailed > 0 || nWarning > 0)
        {
            dbStatus.setStatus(STATUS_GET_Warning_SubOperationsCompleteOneOrMoreFailures);
        }
        /*
         * if all the sub-operations failed then we need to generate a failed or refused status.
         * cf. DICOM part 4, C.4.2.3.1
         * we choose to generate a "Refused - Out of Resources - Unable to perform suboperations" status.
         */
        if ((nFailed > 0) && ((nCompleted + nWarning) == 0))
        {
            dbStatus.setStatus(STATUS_GET_Refused_OutOfResourcesSubOperations);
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

OFCondition QRData::performGetSubOp(const std::string& sopClass,
    [[maybe_unused]] const std::string& sopXfr,
    const std::string& sopInstance,
    const std::string& fname,
    bool& cancelled)
{
    cancelled = false;

    std::unique_ptr<somi::dicom::scu> scu;

    OFCondition cond = getAES()->getRemoteAEManager()->openSCU(m_origassoc, true, scu);
    if (cond.bad())
    {
        nFailed++;
        addFailedUIDInstance(sopInstance);
        _somiVLOG_ERR("Get SCP: storeSCU: [file: %s] Failed to open get sub-association: (%.*s) %s, %s",
            fname.c_str(),
            SOMI_FMT_SV(dcmSOPClassUIDToModality(sopClass)),
            sopClass.c_str(),
            cond.text());
        return DIMSE_ILLEGALASSOCIATION;
    }

    chainLog(*scu);

    T_DIMSE_DetectedCancelParameters cancelParameters;

    cond = scu->storeFile(fname, 0, &cancelParameters);
    if (cond.bad())
    {
        nFailed++;
        addFailedUIDInstance(sopInstance);
        _somiVLOG_ERR("Get SCP: storeSCU: [file: %s] No presentation context for: (%.*s) %s, %s",
            fname.c_str(),
            SOMI_FMT_SV(dcmSOPClassUIDToModality(sopClass)),
            sopClass.c_str(),
            cond.text());
        return DIMSE_NOVALIDPRESENTATIONCONTEXTID;
    }

    if (cond.good())
    {
        if (cancelParameters.cancelEncountered)
        {
            if (m_origpresid == cancelParameters.presId && m_origmsgid == cancelParameters.req.MessageIDBeingRespondedTo)
            {
                cancelled = true;
            }
            else
            {
                _somiVLOG_ERR("Get SCP: Unexpected C-Cancel-RQ encountered: pid=%d, mid=%d",
                    static_cast<int>(cancelParameters.presId),
                    static_cast<int>(cancelParameters.req.MessageIDBeingRespondedTo));
            }
        }
        if (infoLevelVerbosity())
        {
            _somiVLOG_INFO("Get SCP: Received Store SCU RSP [Status=%s]", DU_cstoreStatusString(scu->getLastStatusCode()));
        }
        if (scu->getLastStatusCode() == STATUS_Success)
        {
            /* everything ok */
            nCompleted++;
        }
        else if ((scu->getLastStatusCode() & 0xf000) == 0xb000)
        {
            /* a warning status message */
            nWarning++;
            _somiVLOG_WARN("Get SCP: Store Warning: Response Status: %s", DU_cstoreStatusString(scu->getLastStatusCode()));
        }
        else
        {
            nFailed++;
            addFailedUIDInstance(sopInstance);
            /* print a status message */
            _somiVLOG_ERR("Get SCP: Store Failed: Response Status: %s", DU_cstoreStatusString(scu->getLastStatusCode()));
        }
    }
    else
    {
        nFailed++;
        addFailedUIDInstance(sopInstance);

        std::string temp_str;
        _somiVLOG_ERR("Get SCP: storeSCU: Store Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
    }
    return cond;
}

OFCondition QRData::getNextImage(DcmQueryRetrieveDatabaseStatus& dbStatus)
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
            dbStatus.setStatus(STATUS_GET_Failed_UnableToProcess);
        }

        _somiVLOG_ERR("moveSCP: Database: nextMoveResponse Failed (%s):", DU_cgetStatusString(dbStatus.status()));
        return cond;
    }

    if (dbStatus.status() == STATUS_Pending)
    {
        bool getCancelled = false;

        /* perform sub-op */
        cond = performGetSubOp(subImgSOPClass, subImgTransferSyntax, subImgSOPInstance, subImgFileName, getCancelled);

        if (getCancelled)
        {
            dbStatus.setStatus(STATUS_GET_Cancel_SubOperationsTerminatedDueToCancelIndication);
            if (infoLevelVerbosity())
            {
                _somiLOG_INFO("Get SCP: Received C-Cancel RQ");
            }
        }

        if (cond != EC_Normal)
        {
            std::string temp_str;
            _somiVLOG_ERR("getSCP: Get Sub-Op Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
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

}
}