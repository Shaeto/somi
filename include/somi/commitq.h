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