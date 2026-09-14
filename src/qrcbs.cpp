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

SomiQueryRetrieveStoreContext::SomiQueryRetrieveStoreContext(const std::string& storageName,
    DcmQueryRetrieveDatabaseHandle& handle,
    std::unique_ptr<DcmFileFormat> ff,
    bool correctuidpadding,
    bool ignoreStoreData,
    bool hasAccess,
    int completeStudyMode,
    std::optional<somi::incoming::CallManager::index_type> aeicProgressStatus)
: m_storageName(storageName)
, m_dbHandle(handle)
, m_dcmff(std::move(ff))
, m_dimse_status(STATUS_Success)
, m_correctUIDPadding(correctuidpadding)
, m_ignoreStoreData(ignoreStoreData)
, m_sequenceType(EET_ExplicitLength)
, m_groupLength(EGL_recalcGL)
, m_paddingType(EPD_withoutPadding)
, m_filepad(0)
, m_itempad(0)
, m_useMetaheader(true)
, m_image_params(NULL)
, m_newImages(0)
, m_dupImages(0)
, m_newStudies(0)
, m_hasAccessPermissions(hasAccess)
, m_completeStudyMode(completeStudyMode)
, m_aeicProgressStatus(aeicProgressStatus)
{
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
            {
                somi::list* image_params = getImageParams();
                if (image_params)
                {
                    image_params->Add64("t1", getTimeMilliseconds());
                }
            }
            break;
        case DIMSE_StoreEnd:
            _somiVLOG_INFO(
                "XMIT Finished (%" SIZE_T_FMT "d : %" SIZE_T_FMT "d)", progress->totalBytes, progress->progressBytes);
            if (m_aeicProgressStatus.has_value())
            {
                getIncomingCallManager()->updateExpectedData(*m_aeicProgressStatus, progress->totalBytes, false);
            }
            {
                somi::list* image_params = getImageParams();
                if (image_params)
                {
                    image_params->Add64("t2", getTimeMilliseconds());
                    image_params->Add64("s1", (uint64_t) progress->progressBytes);
                }
            }
            break;
        default:
            break;
    }

    if (m_aeicProgressStatus.has_value())
    {
        getIncomingCallManager()->updateProcessedData(*m_aeicProgressStatus, progress->progressBytes, false);
    }
}

OFCondition SomiQueryRetrieveStoreContext::saveImageToDB(const T_DIMSE_C_StoreRQ* req, /* original store request */
    const std::string& imageFileName,
    std::unique_ptr<DcmFileFormat> dff,
    /* out */
    T_DIMSE_C_StoreRSP* rsp /* final store response */,
    DcmQueryRetrieveDatabaseStatus& dbStatus)
{
    /* Store image */
    if (m_ignoreStoreData)
    {
        // *stDetail = NULL;
        return EC_Normal; /* nothing else to do */
    }

    dbStatus.setImageParams(getImageParams());

    bool isNewImage, isNewStudy;
    std::string objDescription, studyUID;

    OFCondition cond = m_dbHandle.storeRequest(req->AffectedSOPClassUID,
        req->AffectedSOPInstanceUID,
        imageFileName,
        std::move(dff),
        &dbStatus,
        isNewImage,
        isNewStudy,
        studyUID,
        objDescription);
    if (cond.bad())
    {
        std::string temp_str;
        _somiVLOG_ERR("storeSCP: Database: storeRequest Failed (%s): %s",
            DU_cstoreStatusString(dbStatus.status()),
            DimseCondition::dump(temp_str, cond).c_str());

        return cond;
    }

    if (isNewImage)
        m_newImages++;
    else
        m_dupImages++;

    if (isNewStudy)
    {
        m_newStudies++;
        m_studies.insert(studyUID);
    }
    else
    {
        m_studies.insert(studyUID);
    }

    if (m_aeicProgressStatus.has_value())
        getIncomingCallManager()->updateDescription(*m_aeicProgressStatus, objDescription);

    if (m_completeStudyMode > 0 && m_storageName.length())
    {
        // use 1 hour interval as protection against accidental triggering
        // association handler will set real time period at end of the session
        getDataProcessor()->taskCompleteStudy(m_storageName, studyUID, "", 60 * 60);
    }

    // *stDetail = dbStatus.extractStatusDetail();

    return EC_Normal;
}

void SomiQueryRetrieveStoreContext::checkRequestAgainstDataset(const T_DIMSE_C_StoreRQ* req, /* original store request */
    const char* fname,                                                                       /* filename of dataset */
    DcmDataset* dataSet,                                                                     /* dataset to check */
    T_DIMSE_C_StoreRSP* rsp,                                                                 /* final store response */
    bool uidPadding)                                                                         /* correct UID passing */
{
    DcmFileFormat ff;

    if (dataSet == NULL)
    {
        ff.loadFile(fname);
        dataSet = ff.getDataset();
    }

    /* which SOP class and SOP instance ? */
    DIC_UI sopClass;
    DIC_UI sopInstance;

    if (!DU_findSOPClassAndInstanceInDataSet(dataSet, sopClass, sizeof(sopClass), sopInstance, sizeof(sopInstance), uidPadding))
    {
        _somiVLOG_ERR("Bad image file: %s", fname);
        rsp->DimseStatus = STATUS_STORE_Error_CannotUnderstand;
    }
    else if (strcmp(sopClass, req->AffectedSOPClassUID) != 0)
    {
        rsp->DimseStatus = STATUS_STORE_Error_DataSetDoesNotMatchSOPClass;
        _somiVLOG_ERR("DataSet does not match sop class, file: %s", fname);
    }
    else if (strcmp(sopInstance, req->AffectedSOPInstanceUID) != 0)
    {
        rsp->DimseStatus = STATUS_STORE_Error_DataSetDoesNotMatchSOPClass;
        _somiVLOG_ERR("DataSet does not match sop class, file: %s", fname);
    }
}

void SomiQueryRetrieveStoreContext::callbackHandler(
    /* in */
    T_DIMSE_StoreProgress* progress, /* progress state */
    // cppcheck-suppress constParameterPointer
    T_DIMSE_C_StoreRQ* req,          /* original store request */
    const char* imageFileName,             /* being received into */
    DcmDataset** imageDataSet,       /* being received into */
    /* out */
    T_DIMSE_C_StoreRSP* rsp, /* final store response */
    DcmDataset** stDetail)
{
    DcmQueryRetrieveDatabaseStatus dbStatus(m_dimse_status);

    // функтор установки статуса исполнения на выходе из функции
    auto cleanup = [this, &dbStatus, &stDetail, &rsp](void*)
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
    };

    // исполнитель кода очистки состояния функции на выходе
    std::unique_ptr<void, decltype(cleanup)> scope_guard(reinterpret_cast<void*>((std::uintptr_t) 1), cleanup);

    if (!m_hasAccessPermissions)
    {
        dbStatus.setStatus(STATUS_STORE_Error_CannotUnderstand);
        dbStatus.putErrorComments("Access Denied.");
        return;
    }

    updateDisplay(progress);

    if (progress->state == DIMSE_StoreEnd)
    {
        if (!m_ignoreStoreData)
        {
            if (rsp->DimseStatus == STATUS_Success)
            {
                if ((imageDataSet) && (*imageDataSet))
                {
                    checkRequestAgainstDataset(req, NULL, *imageDataSet, rsp, m_correctUIDPadding);
                }
                else
                {
                    checkRequestAgainstDataset(req, imageFileName, NULL, rsp, m_correctUIDPadding);
                }
            }

            if (rsp->DimseStatus == STATUS_Success)
            {
                OFCondition cond = saveImageToDB(req,
                    m_fileName,
                    (imageDataSet && *imageDataSet) ? std::move(m_dcmff) : std::unique_ptr<DcmFileFormat>(),
                    rsp,
                    dbStatus);
                if (cond.bad() && dbStatus.status() == STATUS_Success)
                {
                    dbStatus.setStatus(STATUS_STORE_Error_CannotUnderstand);
                }
            }
        }
    }
}
