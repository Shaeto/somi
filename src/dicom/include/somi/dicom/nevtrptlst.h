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
