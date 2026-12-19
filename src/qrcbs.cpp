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

#include <somi/qrcbs.h>
#include <dcmtk/dcmnet/diutil.h>
#include <somi/globals.h>  // for getDataProcessor
#include <somi/process.h>
#include <somi/dcmqrdbs.h>
#include <somi/dcmqrdba.h>
#include <somi/utils/utils.h>
#include <somi/invocable.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dicom.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <string.h>
#include <somi/incoming.h>
#include <somi/logfactory.h>
#include <somi/properties/index.h>
#include <somi/utils/list.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>

SomiQueryRetrieveStoreContext::SomiQueryRetrieveStoreContext(DataHandler saver,
    bool ignoreStoreData,
    bool correctuidpadding,
    bool hasAccess,
    std::optional<somi::incoming::CallManager::index_type> aeicProgressStatus)
: m_saver(std::move(saver))
, m_dimse_status(STATUS_Success)
, m_ignoreStoreData(ignoreStoreData)
, m_correctUIDPadding(correctuidpadding)
, m_sequenceType(EET_ExplicitLength)
, m_groupLength(EGL_recalcGL)
, m_paddingType(EPD_withoutPadding)
, m_filepad(0)
, m_itempad(0)
, m_hasAccessPermissions(hasAccess)
, m_aeicProgressStatus(aeicProgressStatus)
, m_transferBeginTime(0)
, m_transferEndTime(0)
, m_transferBytes(0)
{
    (void) m_sequenceType;
    (void) m_groupLength;
    (void) m_paddingType;
    (void) m_filepad;
    (void) m_itempad;
}

SomiQueryRetrieveStoreContext::~SomiQueryRetrieveStoreContext()
{
}

void SomiQueryRetrieveStoreContext::updateDisplay(T_DIMSE_StoreProgress* progress)
{
    if (!progress)
        return;

    switch (progress->state)
    {
        case DIMSE_StoreBegin:
            _somiVLOG_INFO("XMIT Started (%" SIZE_T_FMT "d : %" SIZE_T_FMT "d)", progress->totalBytes, progress->progressBytes);
            if (m_aeicProgressStatus.has_value())
            {
                getIncomingCallManager()->updateExpectedData(*m_aeicProgressStatus, progress->totalBytes, false);
            }
            m_transferBeginTime = getTimeMilliseconds();
            break;
        case DIMSE_StoreEnd:
            _somiVLOG_INFO(
                "XMIT Finished (%" SIZE_T_FMT "d : %" SIZE_T_FMT "d)", progress->totalBytes, progress->progressBytes);
            if (m_aeicProgressStatus.has_value())
            {
                getIncomingCallManager()->updateExpectedData(*m_aeicProgressStatus, progress->totalBytes, false);
            }
            m_transferEndTime = getTimeMilliseconds();
            m_transferBytes = progress->progressBytes;
            break;
        default:
            break;
    }

    if (m_aeicProgressStatus.has_value())
    {
        getIncomingCallManager()->updateProcessedData(*m_aeicProgressStatus, progress->progressBytes, false);
    }
}

void SomiQueryRetrieveStoreContext::checkRequestAgainstDataset(const T_DIMSE_C_StoreRQ* req, /* original store request */
    DcmDataset& dataSet,                                                                     /* dataset to check */
    T_DIMSE_C_StoreRSP* rsp,                                                                 /* final store response */
    bool uidPadding)                                                                         /* correct UID passing */
{
    /* which SOP class and SOP instance ? */
    DIC_UI sopClass;
    DIC_UI sopInstance;

    if (!DU_findSOPClassAndInstanceInDataSet(
            &dataSet, sopClass, sizeof(sopClass), sopInstance, sizeof(sopInstance), uidPadding))
    {
        _somiLOG_ERR("Can not get sop class from dataset");
        rsp->DimseStatus = STATUS_STORE_Error_CannotUnderstand;
    }
    else if (strcmp(sopClass, req->AffectedSOPClassUID) != 0)
    {
        rsp->DimseStatus = STATUS_STORE_Error_DataSetDoesNotMatchSOPClass;
        _somiVLOG_ERR("DataSet does not match sop class (%s <=> %s)", sopClass, req->AffectedSOPClassUID);
    }
    else if (strcmp(sopInstance, req->AffectedSOPInstanceUID) != 0)
    {
        rsp->DimseStatus = STATUS_STORE_Error_DataSetDoesNotMatchSOPClass;
        _somiVLOG_ERR("DataSet does not match sop class (%s <=> %s)", sopInstance, req->AffectedSOPInstanceUID);
    }
}

void SomiQueryRetrieveStoreContext::callbackHandler(
    /* in */
    T_DIMSE_StoreProgress* progress, /* progress state */
    // cppcheck-suppress constParameterPointer
    T_DIMSE_C_StoreRQ* req,                     /* original store request */
    [[maybe_unused]] const char* imageFileName, /* being received into */
    DcmDataset** imageDataSet,                  /* being received into */
    /* out */
    T_DIMSE_C_StoreRSP* rsp, /* final store response */
    DcmDataset** stDetail)
{
    DcmQueryRetrieveDatabaseStatus dbStatus(m_dimse_status);

    // исполнитель кода очистки состояния функции на выходе
    somi::scope_guard scope_guard(
        [this, &dbStatus, &stDetail, &rsp]()
        {
            /* cleanup code here */

            /* set response status */
            rsp->DimseStatus = dbStatus.status();
            *stDetail = dbStatus.extractStatusDetail();

            // запоминаем статус выхода
            m_dimse_status = dbStatus.status();

            if (infoLevelVerbosity())
            {
                std::string temp_str;
                _somiLOG_INFO(DIMSE_dumpMessage(temp_str, *rsp, DIMSE_OUTGOING));
            }
            else if (rsp->DimseStatus != STATUS_Success)
            {
                std::string temp_str;
                _somiVLOG_WARN("NOTICE: StoreSCP: %s", DIMSE_dumpMessage(temp_str, *rsp, DIMSE_OUTGOING).c_str());
            }
        });

    if (!m_hasAccessPermissions)
    {
        dbStatus.setStatus(STATUS_STORE_Error_CannotUnderstand);
        dbStatus.putErrorComments("Access Denied.");
        return;
    }

    updateDisplay(progress);

    if (progress->state == DIMSE_StoreEnd)
    {
        // задана функция сохранения данных ?
        if (!m_ignoreStoreData && m_saver)
        {
            // данные в наличии ?
            if (!imageDataSet || !*imageDataSet)
            {
                dbStatus.setStatus(STATUS_STORE_Error_CannotUnderstand);
                dbStatus.putErrorComments("Null Dataset.");
                return;
            }

            if (rsp->DimseStatus == STATUS_Success)
            {
                checkRequestAgainstDataset(req, **imageDataSet, rsp, m_correctUIDPadding);
            }

            if (rsp->DimseStatus == STATUS_Success)
            {
                // вызываем функция сохранения принятых данных
                OFCondition cond = m_saver(m_transferBeginTime, m_transferEndTime, m_transferBytes, imageDataSet, dbStatus);
                if (cond.bad() && dbStatus.status() == STATUS_Success)
                {
                    dbStatus.setStatus(STATUS_STORE_Error_CannotUnderstand);
                }
            }
        }
    }
}
