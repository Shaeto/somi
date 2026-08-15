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

#ifndef NSSOMI_COMMIT_N_REPORT_QUEUE_H
#define NSSOMI_COMMIT_N_REPORT_QUEUE_H

#include <dcmtk/ofstd/ofcond.h>

#include <somi/worker.h>
#include <somi/logfactory.h>
#include <somi/parallel/worker.h>
#include <somi/net/address.h>
#include <somi/dicom/scu.h>

#define COMMITMENT_QUEUE_SLEEP_INTERVAL 3000
#define COMMITMENT_WORKER_TIME_LIMIT 60 * 60

class SomiCommitReportRequestParameters : public SomiLogger
{
public:
    SomiCommitReportRequestParameters(
        const std::string& transUID, const DcmDataset& report, somi::net::Address localAddress, somi::net::Address dstAddress);

    ~SomiCommitReportRequestParameters() override;

    const somi::net::Address& getLocalAddress() const
    {
        return m_localAddress;
    }

    const somi::net::Address& getDstAddress() const
    {
        return m_dstAddress;
    }

    const std::string& getName() const
    {
        return m_name;
    }

    OFCondition openSCU(std::unique_ptr<somi::dicom::scu>& scu) const;

    DcmDataset& getReportDataset()
    {
        return m_report;
    }

protected:
private:
    std::string m_transUID;

    somi::net::Address m_localAddress;
    somi::net::Address m_dstAddress;

    DcmDataset m_report;

    std::string m_name;
};

class SomiCommitReportWorker : public somi::parallel::worker, public SomiLogger
{
public:
    SomiCommitReportWorker(uint64_t id, std::unique_ptr<SomiCommitReportRequestParameters> params);

    ~SomiCommitReportWorker() override;

    std::unique_ptr<SomiCommitReportRequestParameters>& getParameters()
    {
        return m_params;
    }

private:
    void run() override final;

    std::unique_ptr<SomiCommitReportRequestParameters> m_params;
};

class SomiCommitReportQueue : public somi::parallel::activemanager, public SomiLogger
{
public:
    SomiCommitReportQueue(unsigned int max_workers);

    ~SomiCommitReportQueue() override;

    bool sendCommit(
        const std::string& transUID, const DcmDataset& report, somi::net::Address localAddress, somi::net::Address dstAddress);

private:
    void manage() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t id) override final;

    std::mutex m_incomingMutex;
    std::list<std::unique_ptr<SomiCommitReportRequestParameters>> m_incomings;

    std::mutex m_theMutex;
    std::list<std::unique_ptr<SomiCommitReportRequestParameters>> m_tasks;

    uint64_t m_time_check_slow_workers;
};

#endif