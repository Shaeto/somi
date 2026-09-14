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

#ifndef NSSOMI_DICOM_EVENT_REPORT_LIST_H
#define NSSOMI_DICOM_EVENT_REPORT_LIST_H

#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmnet/dimse.h>

#include <map>

class SomiDcmNEventReportCallback
{
public:
    /// default constructor
    SomiDcmNEventReportCallback()
    {
    }

    /// destructor
    virtual ~SomiDcmNEventReportCallback()
    {
    }

    /** callback method that is called once for each incoming N-EVENT-REPORT-RSP message.
     *  @param request DIMSE command of the original N-EVENT-REPORT request
     *  @param rsp DIMSE command of incoming N-EVENT-REPORT response
     *  @param response dataset of incoming N-EVENT-REPORT response
     *  @param statusDetail dataset of incoming N-EVENT-REPORT response
     */
    virtual DIC_US handleNEventReport(const T_DIMSE_N_EventReportRQ& request,
        const T_DIMSE_N_EventReportRSP& response,
        DcmDataset* rspDataset,
        DcmDataset* statusDetail)
        = 0;

protected:
};

class SomiDcmEventListItem
{
public:
    SomiDcmEventListItem(std::unique_ptr<DcmDataset>&& dset) : m_added(time(0)), m_dset(std::move(dset))
    {
    }

protected:
    time_t m_added;
    std::unique_ptr<DcmDataset> m_dset;
};

class SomiDcmNEventReportListManager : public SomiDcmNEventReportCallback
{
public:
    SomiDcmNEventReportListManager();

    ~SomiDcmNEventReportListManager() override;

    bool open();

    // search for the list obsolete items and remove it from cahe
    void checkObjects();

    DIC_US handleNEventReport(const T_DIMSE_N_EventReportRQ& request,
        const T_DIMSE_N_EventReportRSP& response,
        DcmDataset* rspDataset,
        DcmDataset* statusDetail) override;

protected:
private:
    std::map<std::string, SomiDcmEventListItem> m_events;
    std::mutex m_theMutex;
};

#endif
