/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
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
