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

#include <somi/dicom/conformance.h>
#include <somi/dicom/uid/list.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <somi/dicom/syntax.h>
#include <exception>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace somi
{

namespace dicom
{

static SomiConformanceSCU somiDefaultConformanceSCU;
static SomiConformanceSCP somiDefaultConformanceSCP;

const Conformance& getSomiDefaultConformanceSCU()
{
    return somiDefaultConformanceSCU;
}

const Conformance& getSomiDefaultConformanceSCP()
{
    return somiDefaultConformanceSCP;
}

bool InitSOMIDefaultConformance()
{
    somiDefaultConformanceSCU.init();
    somiDefaultConformanceSCP.init();
    return true;
}

Conformance::Conformance()
{
}

bool Conformance::init()
{
    return true;
}

SomiConformanceSCU::SomiConformanceSCU()
{
    try
    {
        TransferSyntaxArray service_xfer({ UID_LittleEndianExplicitTransferSyntax,
            UID_BigEndianExplicitTransferSyntax,
            UID_LittleEndianImplicitTransferSyntax });

        TransferSyntaxArray storage_xfer(DefaultTransferSyntaxes());

        // Storages
        for (const auto& it : UIDMap())
        {
            if (it.second.properties.subType == EUST_Storage)
                add(it.first, storage_xfer);
        }

        // Verification
        add(std::string(UID_VerificationSOPClass), service_xfer);

        // Query and Retrieve
        add(std::string(UID_FINDModalityWorklistInformationModel), service_xfer);
        add(std::string(UID_FINDPatientRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_FINDStudyRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_GETPatientRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_GETStudyRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_MOVEPatientRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_MOVEStudyRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_RETIRED_FINDGeneralPurposeWorklistInformationModel), service_xfer);

        // Commitment
        add(std::string(UID_StorageCommitmentPushModelSOPClass), service_xfer);

        // General Purpose Worklist
        add(std::string(UID_RETIRED_GeneralPurposeScheduledProcedureStepSOPClass), service_xfer);
        add(std::string(UID_RETIRED_GeneralPurposePerformedProcedureStepSOPClass), service_xfer);
        add(std::string(UID_RETIRED_GeneralPurposeWorklistManagementMetaSOPClass), service_xfer);

        // MPPS
        add(std::string(UID_ModalityPerformedProcedureStepNotificationSOPClass), service_xfer);
        add(std::string(UID_ModalityPerformedProcedureStepRetrieveSOPClass), service_xfer);
        add(std::string(UID_ModalityPerformedProcedureStepSOPClass), service_xfer);

        // UPS
        add(std::string(UID_UnifiedProcedureStepPushSOPClass), service_xfer);
        add(std::string(UID_UnifiedProcedureStepPullSOPClass), service_xfer);
        add(std::string(UID_UnifiedProcedureStepWatchSOPClass), service_xfer);
    }
    catch (const std::exception& e)
    {
        // никогда не говори никогда
    }
}

SomiConformanceSCP::SomiConformanceSCP()
{
    try
    {
        TransferSyntaxArray service_xfer({ UID_LittleEndianExplicitTransferSyntax,
            UID_BigEndianExplicitTransferSyntax,
            UID_LittleEndianImplicitTransferSyntax });

        TransferSyntaxArray storage_xfer(DefaultTransferSyntaxes());

        // Storages
        for (const auto& it : UIDMap())
        {
            if (it.second.properties.subType == EUST_Storage)
                add(it.first, storage_xfer);
        }

        // Verification
        add(std::string(UID_VerificationSOPClass), service_xfer);

        // Query and Retrieve
        add(std::string(UID_FINDModalityWorklistInformationModel), service_xfer);
        add(std::string(UID_FINDPatientRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_FINDStudyRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_GETPatientRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_GETStudyRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_MOVEPatientRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_MOVEStudyRootQueryRetrieveInformationModel), service_xfer);
        add(std::string(UID_RETIRED_FINDGeneralPurposeWorklistInformationModel), service_xfer);

        // Commitment
        add(std::string(UID_StorageCommitmentPushModelSOPClass), service_xfer);

        // General Purpose Worklist
        add(std::string(UID_RETIRED_GeneralPurposeScheduledProcedureStepSOPClass), service_xfer);
        add(std::string(UID_RETIRED_GeneralPurposePerformedProcedureStepSOPClass), service_xfer);
        add(std::string(UID_RETIRED_GeneralPurposeWorklistManagementMetaSOPClass), service_xfer);

        // MPPS
        add(std::string(UID_ModalityPerformedProcedureStepNotificationSOPClass), service_xfer);
        add(std::string(UID_ModalityPerformedProcedureStepRetrieveSOPClass), service_xfer);
        add(std::string(UID_ModalityPerformedProcedureStepSOPClass), service_xfer);

        // UPS
        add(std::string(UID_UnifiedProcedureStepPushSOPClass), service_xfer);
        add(std::string(UID_UnifiedProcedureStepPullSOPClass), service_xfer);
        add(std::string(UID_UnifiedProcedureStepWatchSOPClass), service_xfer);
    }
    catch (const std::exception& e)
    {
        // никогда не говори никогда
    }
}

}
}