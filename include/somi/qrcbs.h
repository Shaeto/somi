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
    /** constructor
     *  @param handle reference to database handle
     *  @param options options for the Q/R service
     *  @param ff pointer to DcmFileformat object to be used for storing the dataset
     *  @param correctuidpadding flag indicating whether space padded UIDs should be silently corrected
     */
    SomiQueryRetrieveStoreContext(const std::string& storageName,
        DcmQueryRetrieveDatabaseHandle& handle,
        std::unique_ptr<DcmFileFormat> ff,
        bool correctuidpadding,
        bool ignoreStoreData,
        bool hasAccess,
        int completeStudyMode,
        std::optional<somi::incoming::CallManager::index_type> aeicProgressStatus = std::nullopt);

    ~SomiQueryRetrieveStoreContext() override;

    /** set file name under which the image should be stored
     *  @param fn file name. String is not copied.
     */
    void setFileName(std::string fn)
    {
        m_fileName = fn;
    }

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

    void putImageParams(somi::list&& params)
    {
        m_image_params = std::move(params);
    }

    somi::list& imageParams()
    {
        return m_image_params;
    }

    int getNumNewImages() const
    {
        return m_newImages;
    }
    int getNumDupImages() const
    {
        return m_dupImages;
    }
    int getNumNewStudies() const
    {
        return m_newStudies;
    }

    std::set<std::string>& getStudiesUIDs()
    {
        return m_studies;
    }

private:
    void updateDisplay(T_DIMSE_StoreProgress* progress);

    OFCondition saveImageToDB(const T_DIMSE_C_StoreRQ* req, /* original store request */
        const std::string& imageFileName,
        std::unique_ptr<DcmFileFormat> dff,
        /* out */
        T_DIMSE_C_StoreRSP* rsp, /* final store response */
        DcmQueryRetrieveDatabaseStatus& dbStatus);

    void checkRequestAgainstDataset(const T_DIMSE_C_StoreRQ* req, /* original store request */
        const char* fname,                                        /* filename of dataset */
        DcmDataset* dataSet,                                      /* dataset to check */
        T_DIMSE_C_StoreRSP* rsp,                                  /* final store response */
        bool uidPadding);                                         /* correct UID padding */

    /// storage name, we need to for complete mode handler
    std::string m_storageName;

    /// reference to database handle
    DcmQueryRetrieveDatabaseHandle& m_dbHandle;

    /// file name under which the incoming image should be stored
    std::string m_fileName;

    /// DICOM file format into which the image is received
    std::unique_ptr<DcmFileFormat> m_dcmff;

    /// current DIMSE status
    DIC_US m_dimse_status;

    /// flag indicating whether space padded UIDs should be silently corrected
    bool m_correctUIDPadding;

    bool m_ignoreStoreData;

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

    /// write DICOM files with DICOM metaheader
    bool m_useMetaheader;

    somi::list m_image_params;

    int m_newImages;
    int m_dupImages;
    int m_newStudies;

    /// list of stored studies
    std::set<std::string> m_studies;

    /// true if requestor has access permissions for this service
    bool m_hasAccessPermissions;

    /// content of aeLocalCompleteStudyMode field from the receiving local device
    int m_completeStudyMode;

    /// C_Store progress handler
    std::optional<somi::incoming::CallManager::index_type> m_aeicProgressStatus;
};

#endif
