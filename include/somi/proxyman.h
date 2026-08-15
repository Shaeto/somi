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
