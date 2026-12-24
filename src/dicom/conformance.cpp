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

bool Conformance::supported(const SyntaxConfiguration& ref, const std::string& class_uid) const
{
    // класс поддерживается в одной из конфигураций ?
    if (!supported(class_uid) && !ref.supported(class_uid))
        return false;

    // класс не выключен в ссылочной конфигурации ?
    return !ref.disabled(class_uid);
}

bool Conformance::supported(const SyntaxConfiguration& ref, const std::string& class_uid, const std::string& xfer_uid) const
{
    // синтаксис выключен в ссылочной конфигурации ?
    if (ref.disabled(class_uid, xfer_uid))
        return false;

    // поддерживается в базовой или ссылочной конфигурациях ?
    return supported(class_uid, xfer_uid) || ref.supported(class_uid, xfer_uid);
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