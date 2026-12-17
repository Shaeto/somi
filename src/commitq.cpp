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

#include <dcmtk/dcmdata/dcdeftag.h>
#include <somi/globals.h>
#include <somi/aes.h>
#include <somi/remoteaes.h>
#include <somi/dicom/scu.h>
#include <somi/commitq.h>
#include <somi/utils/utils.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofstd.h>
#include <stdint.h>
#include <time.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/parallel/worker.h>
#include <somi/worker.h>
#include <memory>
#include <list>
#include <string>
#include <utility>

// parameters
SomiCommitReportRequestParameters::SomiCommitReportRequestParameters(
    const std::string& transUID, const DcmDataset& report, somi::net::Address localAddress, somi::net::Address dstAddress)
: m_transUID(transUID)
, m_localAddress(localAddress)
, m_dstAddress(dstAddress)
, m_report(report)
{
    m_name = m_transUID + " [" + m_localAddress.toString() + "]->[" + m_dstAddress.toString() + "]";

    setLogPrefix(m_name);
}

SomiCommitReportRequestParameters::~SomiCommitReportRequestParameters()
{
}

OFCondition SomiCommitReportRequestParameters::openSCU(std::unique_ptr<somi::dicom::scu>& scu) const
{
    OFCondition cond
        = getAES()->getRemoteAEManager()->openSCU(SomiAeRemoteManager::MatchType::kFull, m_localAddress, m_dstAddress, scu, 0);
    if (cond.bad())
    {
        std::string temp_str;
        _somiVLOG_ERR("Get SCU Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
        return cond;
    }

    _somiLOG_INFO("SCU is initialized");

    return EC_Normal;
}

// worker
SomiCommitReportWorker::SomiCommitReportWorker(uint64_t id, std::unique_ptr<SomiCommitReportRequestParameters> params)
: somi::parallel::worker(id)
, m_params(std::move(params))
{
    // "nrepwrk"
}

SomiCommitReportWorker::~SomiCommitReportWorker(void)
{
}

void SomiCommitReportWorker::run()
{
    if (m_params)
    {
        setLogPrefix(m_params->getName());

        std::unique_ptr<somi::dicom::scu> scu;
        OFCondition cond = m_params->openSCU(scu);
        if (cond.bad())
        {
            _somiLOG_ERR("No SCU, exiting...");
            return;
        }

        // copy connection id from scu object, we need this for chained logging
        setLogChainId(scu->getLogChainId());

        chainLog(*scu);

        scu->showPresentationContexts(true);

        cond = scu->createAssociation();
        if (cond.bad())
        {
            std::string temp_str;
            _somiVLOG_ERR("Association failed: %s", DimseCondition::dump(temp_str, cond).c_str());
            return;
        }

        scu->addCommitContext();

        // request association
        cond = scu->requestAssociation();
        if (cond.bad())
        {
            _somiVLOG_ERR("Can't request association: %s", cond.text());
            return;
        }

        T_ASC_PresentationContextID pcId;

        // Determine SOP Class from presentation context
        pcId = scu->findAcceptedPresentationContextID(
            UID_StorageCommitmentPushModelSOPClass /*, UID_LittleEndianImplicitTransferSyntax*/);
        if (pcId)
        {
            T_DIMSE_Message request, response;
            T_DIMSE_N_EventReportRQ& reportReq = request.msg.NEventReportRQ;

            DcmDataset *statusDetail = NULL, *rspDataset = NULL;
            DcmDataset& rqDataset = m_params->getReportDataset();

            request.CommandField = DIMSE_N_EVENT_REPORT_RQ;
            reportReq.MessageID = 0;
            reportReq.DataSetType = DIMSE_DATASET_PRESENT;
            reportReq.EventTypeID = rqDataset.tagExistsWithValue(DCM_FailedSOPSequence) ? 2 : 1;

            OFStandard::strlcpy(
                reportReq.AffectedSOPClassUID, UID_StorageCommitmentPushModelSOPClass, sizeof(reportReq.AffectedSOPClassUID));
            OFStandard::strlcpy(reportReq.AffectedSOPInstanceUID,
                UID_StorageCommitmentPushModelSOPInstance,
                sizeof(reportReq.AffectedSOPInstanceUID));

            // strcpy(eventRQ.msg.NEventReportRQRequestedSOPInstanceUID, UID_StorageCommitmentPushModelSOPInstance);
            // OFStandard::strlcpy(reportReq.RequestedSOPInstanceUID, sopInstanceUID.c_str(),
            // sizeof(actionReq.RequestedSOPInstanceUID));

            cond = scu->sendNRequest(pcId, request, &rqDataset, response, statusDetail, rspDataset);

            if (cond.bad())
            {
                _somiVLOG_ERR("Failed to send Commitment N-Report RQ: %s", cond.text());
            }

            if (response.msg.NEventReportRSP.DimseStatus != 0)
            {
                _somiVLOG_WARN("Remote device returned DIMSE Status: 0x%04X", response.msg.NEventReportRSP.DimseStatus);
            }

            if (rspDataset)
            {
                delete rspDataset;
            }
            if (statusDetail)
            {
                delete statusDetail;
            }
        }
        else
        {
            _somiLOG_ERR("Remote device has declined Commitment Push Model SOP Class");
        }
    }
    else
    {
        _somiLOG_ERR("Empty parameters!");
    }
}

// manager
SomiCommitReportQueue::SomiCommitReportQueue(unsigned int max_workers)
: somi::parallel::activemanager(max_workers, 100)
, SomiLogger(getLogStorageFactory(), SOMI_DICOMCOMMANDHANDLERMANAGER_LOG)
{
    m_time_check_slow_workers = 0;
}

SomiCommitReportQueue::~SomiCommitReportQueue(void)
{
}

void SomiCommitReportQueue::manage()
{
    somi::parallel::activemanager::manage();

    uint64_t now = getUpTimeSeconds();
    if (now > m_time_check_slow_workers)
    {
        size_t num_slow_workers = getNumSlowWorkers(COMMITMENT_WORKER_TIME_LIMIT);

        if (num_slow_workers)
        {
            _somiVLOG_WARN("%u of %u commitment reporters are running > %u secs!",
                static_cast<unsigned int>(num_slow_workers),
                m_last_known_number_of_workers,
                static_cast<unsigned int>(COMMITMENT_WORKER_TIME_LIMIT));
        }
        m_time_check_slow_workers = now + COMMITMENT_WORKER_TIME_LIMIT + 10;
    }
}

std::unique_ptr<somi::worker> SomiCommitReportQueue::makeNextWorker(somi::worker::worker_id_t id)
{
    if (m_tasks.empty())
        return nullptr;

    std::unique_ptr<SomiCommitReportRequestParameters> task_params = std::move(m_tasks.front());
    m_tasks.pop_front();

    return std::make_unique<SomiCommitReportWorker>(id, std::move(task_params));
}

bool SomiCommitReportQueue::sendCommit(
    const std::string& transUID, const DcmDataset& report, somi::net::Address localAddress, somi::net::Address dstAddress)
{
    SomiCommitReportRequestParameters* params
        = new SomiCommitReportRequestParameters(transUID, report, localAddress, dstAddress);

    _somiVLOG_WARN("Commitment N-Report PUSH request: %s", params->getName().c_str());

    chainLog(params);
    {
        auto locker = acquireManagerWriteLock();

        m_tasks.emplace_back(params);
    }
    wakeUpManager();

    return true;
}
