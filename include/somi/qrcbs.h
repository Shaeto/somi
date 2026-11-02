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

#ifndef NSSOMI_QRCBS_H
#define NSSOMI_QRCBS_H

#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofcmdln.h>

#include <somi/logfactory.h>
#include <somi/dcmqrdbs.h>
#include <somi/incoming.h>

#include <set>

class DcmQueryRetrieveDatabaseHandle;
class DcmFileFormat;

/** this class maintains the context information that is passed to the
 *  callback function called by DIMSE_storeProvider.
 */
class SomiQueryRetrieveStoreContext : public SomiLogger
{
public:
    using DataHandler = std::function<OFCondition(uint64_t, uint64_t, uint64_t, DcmDataset**, DcmQueryRetrieveDatabaseStatus&)>;

    /** constructor
     *  @param handle reference to database handle
     *  @param options options for the Q/R service
     *  @param ff pointer to DcmFileformat object to be used for storing the dataset
     *  @param correctuidpadding flag indicating whether space padded UIDs should be silently corrected
     */
    SomiQueryRetrieveStoreContext(DataHandler saver,
        bool ignoreStoreData,
        bool correctuidpadding,
        bool hasAccess,
        std::optional<somi::incoming::CallManager::index_type> aeicProgressStatus = std::nullopt);

    ~SomiQueryRetrieveStoreContext() override;

    /** set DIMSE status
     *  param status new status
     */
    void setStatus(DIC_US status)
    {
        m_dimse_status = status;
    }

    DIC_US getStatus() const
    {
        return m_dimse_status;
    }

    uint64_t getTransferBeginTime() const
    {
        return m_transferBeginTime;
    }

    uint64_t getTansferEndTime() const
    {
        return m_transferEndTime;
    }

    uint64_t getTransferBytes() const
    {
        return m_transferBytes;
    }

    /** callback handler called by the DIMSE_storeProvider callback function.
     *  @param progress progress state (in)
     *  @param req original store request (in)
     *  @param imageFileName being received into (in)
     *  @param imageDataSet being received into (in)
     *  @param rsp  final store response (out)
     *  @param stDetail status detail dataset (out)
     */
    void callbackHandler(T_DIMSE_StoreProgress* progress,
        T_DIMSE_C_StoreRQ* req,
        const char* imageFileName,
        DcmDataset** imageDataSet,
        T_DIMSE_C_StoreRSP* rsp,
        DcmDataset** stDetail);

private:
    void updateDisplay(T_DIMSE_StoreProgress* progress);

    void checkRequestAgainstDataset(const T_DIMSE_C_StoreRQ* req, /* original store request */
        DcmDataset& dataSet,                                      /* dataset to check */
        T_DIMSE_C_StoreRSP* rsp,                                  /* final store response */
        bool uidPadding);                                         /* correct UID padding */

    /// data handler function
    const DataHandler m_saver;

    /// current DIMSE status
    DIC_US m_dimse_status;

    /// should we ignore received data ?
    bool m_ignoreStoreData;

    /// flag indicating whether space padded UIDs should be silently corrected
    bool m_correctUIDPadding;

    /// sequence encoding when writing DICOM files
    E_EncodingType m_sequenceType;

    /// group length encoding when writing DICOM files
    E_GrpLenEncoding m_groupLength;

    /// padding algorithm for writing DICOM files
    E_PaddingEncoding m_paddingType;

    /// block size for file padding, pad DICOM files to multiple of this value
    OFCmdUnsignedInt m_filepad;

    /// block size for item padding, pad DICOM files to multiple of this value
    OFCmdUnsignedInt m_itempad;

    /// true if requestor has access permissions for this service
    bool m_hasAccessPermissions;

    /// C_Store progress handler
    std::optional<somi::incoming::CallManager::index_type> m_aeicProgressStatus;

    /// transfer start unix epoch (ms)
    uint64_t m_transferBeginTime;

    /// transfer end unix epoch (ms)
    uint64_t m_transferEndTime;

    /// data transferred (bytes)
    uint64_t m_transferBytes;
};

#endif
