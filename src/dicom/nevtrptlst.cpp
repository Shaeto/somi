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
