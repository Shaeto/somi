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

#include <somi/dicom/access.h>
#include <somi/dicom/uid/list.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <unordered_map>
#include <utility>

namespace somi
{

namespace dicom
{

class AccessLevelStorage
{
public:
    AccessLevelStorage()
    : m_levels({ // Verification
          { UID_VerificationSOPClass, 0 },

          // Worklist and Query/Retrieve
          { UID_FINDModalityWorklistInformationModel, AccessLevelRead },
          { UID_FINDPatientRootQueryRetrieveInformationModel, AccessLevelRead },
          { UID_RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel, AccessLevelRead },
          { UID_FINDStudyRootQueryRetrieveInformationModel, AccessLevelRead },
          { UID_GETPatientRootQueryRetrieveInformationModel, AccessLevelRead },
          { UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel, AccessLevelRead },
          { UID_GETStudyRootQueryRetrieveInformationModel, AccessLevelRead },
          { UID_MOVEPatientRootQueryRetrieveInformationModel, AccessLevelRead | AccessLevelWrite },
          { UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel, AccessLevelRead | AccessLevelWrite },
          { UID_MOVEStudyRootQueryRetrieveInformationModel, AccessLevelRead | AccessLevelWrite },
          { UID_RETIRED_FINDGeneralPurposeWorklistInformationModel, AccessLevelRead },

          // Storage Commitment
          { UID_StorageCommitmentPushModelSOPClass, AccessLevelRead },

          // General Purpose Worklist
          { UID_RETIRED_GeneralPurposeScheduledProcedureStepSOPClass, AccessLevelWrite },
          { UID_RETIRED_GeneralPurposePerformedProcedureStepSOPClass, AccessLevelWrite },
          { UID_RETIRED_GeneralPurposeWorklistManagementMetaSOPClass, AccessLevelWrite },

          // MPPS
          { UID_ModalityPerformedProcedureStepNotificationSOPClass, AccessLevelWrite },
          { UID_ModalityPerformedProcedureStepRetrieveSOPClass, AccessLevelWrite },
          { UID_ModalityPerformedProcedureStepSOPClass, AccessLevelWrite },

          // UPS
          { UID_UnifiedProcedureStepPushSOPClass, AccessLevelWrite },
          { UID_UnifiedProcedureStepPullSOPClass, AccessLevelRead | AccessLevelWrite },
          { UID_UnifiedProcedureStepWatchSOPClass, AccessLevelRead | AccessLevelWrite } })
    {
    }

    int mode(const std::string& SOPClassUID, int default_level) const
    {
        const auto& it1 = m_levels.find(SOPClassUID);
        if (it1 != m_levels.end())
            return it1->second;

        const auto& it2 = UIDMap().find(SOPClassUID);
        if (it2 != UIDMap().end() && it2->second.storageType)
        {
            return AccessLevelWrite;
        }

        return default_level;
    }

private:
    std::unordered_map<std::string, int> m_levels;
};

static AccessLevelStorage g_AccessLevelStorage;

int getClassAccessLevel(const std::string& SOPClassUID, int default_level)
{
    return g_AccessLevelStorage.mode(SOPClassUID, default_level);
}

std::string showClassAccessLevel(int level)
{
    std::string s;

    if (level & AccessLevelRead)
        s += ":Read";

    if (level & AccessLevelWrite)
        s += ":Write";

    if (s.empty())
        return ":None";

    return s;
}

}
}