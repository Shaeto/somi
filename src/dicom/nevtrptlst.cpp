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

#include <dcmtk/dcmnet/dimse.h>
#include <somi/dicom/nevtrptlst.h>
#include <dcmtk/dcmnet/dicom.h>
#include <string>

SomiDcmNEventReportListManager::SomiDcmNEventReportListManager()
{
}

SomiDcmNEventReportListManager::~SomiDcmNEventReportListManager()
{
}

bool SomiDcmNEventReportListManager::open()
{
    return true;
}

void SomiDcmNEventReportListManager::checkObjects()
{
}

DIC_US SomiDcmNEventReportListManager::handleNEventReport([[maybe_unused]] const T_DIMSE_N_EventReportRQ& request,
    [[maybe_unused]] const T_DIMSE_N_EventReportRSP& response,
    [[maybe_unused]] DcmDataset* rspDataset,
    [[maybe_unused]] DcmDataset* statusDetail)
{
    return STATUS_Success;
}
