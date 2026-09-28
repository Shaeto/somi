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

#ifndef PERL_SOMI_DICOM_NETWORK
#define PERL_SOMI_DICOM_NETWORK

#include <dcmtk/dcmnet/diutil.h>
#include <somi/dicom/scu.h>
#include <somi/logfactory.h>

// network helper classes
class SomiDcmScuW : public SomiLogger
{
public:
    SomiDcmScuW(SomiLogStorage* log);

    OFCondition open(
        const std::string& callingAddress, const std::string& calledAddress, unsigned int timeout, unsigned pdu_size);

    virtual ~SomiDcmScuW();

    void close();
    OFCondition createAssociation();
    OFCondition requestAssociation();

    OFCondition addPresentationContext(const std::string& sopClassUid, const std::list<std::string>& transferSyntaxes);
    OFCondition addPresentationContextsFromFiles(const std::list<std::string>& fileList);
    OFCondition storeFile(const std::string& fname);
    OFCondition store(DcmFileFormat& dfile);

    // GET
    OFCondition get(const std::string& root, DcmDataset& request, SomiDcmGetSCUCallback& cb);

    // FIND
    OFCondition find(const std::string& root, DcmDataset& request, std::list<DcmDataset*>& result);

    // Modality Worklist
    OFCondition findWorklist(DcmDataset& request, std::list<DcmDataset*>& result);

    // UPS
    OFCondition createUPS(std::string& uid, DcmDataset& workitem);
    OFCondition updateUPS(const std::string& uid, DcmDataset& items);
    OFCondition getUPS(const std::string& uid, DcmDataset& result);
    OFCondition findUPS(DcmDataset& request, std::list<DcmDataset*>& result);
    OFCondition deleteUPS(const std::string& uid);

    // DICOM N-REPORT-RQ
    OFCondition nreportRQ(const std::string& SOPClassUID,
        const std::string& SOPInstanceUID,
        unsigned int eventTypeID,
        DcmDataset& dset,
        unsigned int& DimseStatus);

    // DICOM N-ACTION-RQ
    OFCondition nactionRQ(const std::string& SOPClassUID,
        const std::string& SOPInstanceUID,
        unsigned int actionTypeID,
        DcmDataset& dset,
        unsigned int& DimseStatus);

    // DICOM COMMITMENT RQ
    OFCondition commitRQ(bool asyncMode,
        DcmDataset* rqDataset,
        std::function<void(const T_DIMSE_N_ActionRSP& response, DcmDataset* rspDataset, DcmDataset* statusDetail)>
            nactionRSPHandler,
        std::function<void(const T_DIMSE_N_EventReportRQ& request, DcmDataset* rqDataset, DcmDataset* statusDetail)>
            nreportRQHandler);

    DIC_US getLastStatusCode() const;
    std::string getLastAffectedSOPInstanceUID() const;

protected:
private:
    std::unique_ptr<somi::dicom::scu> m_scu;
    std::string m_getLastAffectedSOPInstanceUID;
};

#endif
