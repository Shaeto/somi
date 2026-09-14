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

#ifndef NSSOMI_DICOM_PROXY_MANAGER_H
#define NSSOMI_DICOM_PROXY_MANAGER_H

#include <mutex>

#include <dcmtk/dcmnet/dimse.h>

#include <somi/logfactory.h>
#include <somi/dsi.h>
#include <somi/parallel/worker.h>
#include <somi/proxies.h>

class SomiCMoveSynchronizedCallbackPostBox
{
public:
    SomiCMoveSynchronizedCallbackPostBox();

    virtual ~SomiCMoveSynchronizedCallbackPostBox()
    {
        cancel();
    }

    bool finished() const
    {
        return m_finished;
    }

    void finish()
    {
        m_finished = true;
    }

    void cancel()
    {
        m_cancelled = true;
        m_theSemaphore.release();
    }

    bool cancelled() const
    {
        return m_cancelled;
    }

    bool getNextObject(unsigned int timeout_sec,
        somi::net::DicomSession& objectSession,
        std::string& SOPClassUID,
        std::string& TransferSyntax,
        std::string& SOPInstanceUID,
        std::string& fileName,
        bool& removeFile,
        unsigned int& remaining);

    void addObject(const somi::net::DicomSession& session,
        const std::string& SOPClassUID,
        const std::string& TransferSyntax,
        const std::string& SOPInstanceUID,
        const std::string& fileName,
        bool removeFile);

protected:
private:
    volatile bool m_finished;
    volatile bool m_cancelled;

    std::mutex m_theMutex;
    std::binary_semaphore m_theSemaphore;

    somi::dsi::node m_box;
};

class SomiProxyRequestManager : public somi::parallel::activemanager, public SomiLogger
{
public:
    SomiProxyRequestManager(unsigned int workers = 30);

    ~SomiProxyRequestManager() override;

    OFCondition proxyCFindRequest(const SomiProxyManager::index_type& rule_index,
        const std::string& SOPClassUID,
        T_DIMSE_Priority priority,
        const somi::net::DicomSession& session,
        const somi::data::object& req,
        std::vector<std::unique_ptr<somi::data::object>>& res) const;

    OFCondition proxyGetRequest(const SomiProxyManager::index_type& rule_index,
        std::shared_ptr<SomiCMoveSynchronizedCallbackPostBox> box,
        DIC_US moveMsgID,
        const std::string& SOPClassUID,
        T_DIMSE_Priority priority,
        const somi::net::DicomSession& session,
        const somi::data::object& req);

    OFCondition proxyMoveRequest(const SomiProxyManager::index_type& rule_index,
        std::shared_ptr<SomiCMoveSynchronizedCallbackPostBox> box,
        DIC_US moveMsgID,
        const std::string& SOPClassUID,
        T_DIMSE_Priority priority,
        const somi::net::DicomSession& session,
        const somi::data::object& req);

    OFCondition proxyCommitmentNActionRequest(const SomiProxyManager::index_type& rule_index,
        const somi::net::DicomSession& session,
        const T_DIMSE_N_ActionRQ& rq,
        const DcmDataset& rqData,
        DcmDataset& result) const;

    OFCondition proxyCommitmentNReportRequest(const somi::net::DicomSession& session,
        const T_DIMSE_N_EventReportRQ& rq,
        const DcmDataset& rqData,
        const somi::list& parameters) const;

    void notifyMoveRequest(DIC_US moveMsgID,
        const somi::net::DicomSession& session,
        const std::string& SOPClassUID,
        const std::string& TransferSyntax,
        const std::string& SOPInstanceUID,
        const std::string& fileName,
        bool removeFile);

private:
    std::list<std::unique_ptr<somi::worker>> m_tasks;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t id) override final;
};

#endif
