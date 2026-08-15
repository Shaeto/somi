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

#ifndef NSSOMI_DICOM_PRIOR_PULLER_H
#define NSSOMI_DICOM_PRIOR_PULLER_H

#include <list>
#include <mutex>

#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/assoc.h>

#include <somi/parallel/worker.h>
#include <somi/dataobj.h>
#include <somi/enums.h>
#include <somi/net/address.h>
#include <somi/logfactory.h>
#include <somi/dicom/scu.h>

#include <somi/properties/priorentry.h>

class deAeRemoteEntry;
class deAeLocalEntry;
class deAeACLEntry;
class DcmDataset;
class SomiStorage;

#define PRIOR_PULLER_WORKER_TIME_LIMIT 60 * 60

class SomiPriorRequestParameters : public SomiLogger
{
public:
    SomiPriorRequestParameters(const somi::net::Address& callingAddress,
        const somi::net::Address& calledAddress,
        unsigned int fetchLimit,
        unsigned int findLimit,
        unsigned int exeDelay,
        const std::vector<somi::net::Address>& sources,
        somi::props::PriorEntry::ReqType reqType,
        const std::string& filterScript,
        std::unique_ptr<somi::data::object> src_mo,
        std::unique_ptr<somi::data::object> req);

    ~SomiPriorRequestParameters() override;

    bool validate();

    const std::string& getStudyUid() const
    {
        return m_studyUid;
    }

    const std::string& getStudyStorageName() const
    {
        return m_storageName;
    }

    std::unique_ptr<somi::data::object>& requestDataset()
    {
        return m_req;
    }

    std::unique_ptr<somi::data::object>& sourceDataset()
    {
        return m_src_mo;
    }

    const somi::net::Address& callingAddress() const
    {
        return m_callingAddress;
    }

    const somi::net::Address& calledAddress() const
    {
        return m_calledAddress;
    }

    const std::string& getFilterScript() const
    {
        return m_filterScript;
    }

    void startSourceServers();

    std::unique_ptr<somi::dicom::scu> getNextSCU();

    const std::string& getName() const
    {
        return m_name;
    }

    uint64_t getTimeAdded() const
    {
        return m_added;
    }

    somi::props::PriorEntry::ReqType getReqType() const
    {
        return m_reqType;
    }

    void setReqType(somi::props::PriorEntry::ReqType value)
    {
        m_reqType = value;
    }

    bool discoverStudySOPClasses() const
    {
        return false;
    }

    unsigned int getFetchLimit() const
    {
        return m_fetchLimit;
    }

    unsigned int getFindLimit() const
    {
        return m_findLimit;
    }

    unsigned int getExecuteDelay() const
    {
        return m_exeDelay;
    }

protected:
private:
    std::unique_ptr<somi::data::object> m_req;
    std::unique_ptr<somi::data::object> m_src_mo;
    size_t m_source_pos;
    std::vector<somi::net::Address> m_sources;
    somi::props::PriorEntry::ReqType m_reqType;
    std::string m_studyUid;
    std::string m_storageName;
    somi::net::Address m_callingAddress;
    somi::net::Address m_calledAddress;
    std::string m_filterScript;

    std::string m_name;
    unsigned int m_fetchLimit;
    unsigned int m_findLimit;
    unsigned int m_exeDelay;

    uint64_t m_added;
};

class SomiPriorRequestWorker : public somi::parallel::worker, public SomiLogger
{
public:
    SomiPriorRequestWorker(uint64_t worker_id, std::unique_ptr<SomiPriorRequestParameters> params);

    ~SomiPriorRequestWorker() override;

    bool canRetry() const
    {
        return m_retry;
    }

    std::unique_ptr<SomiPriorRequestParameters>& getParameters()
    {
        return m_params;
    }

protected:
private:
    void run() override final;

    std::unique_ptr<SomiPriorRequestParameters> m_params;

    bool m_retry;
};

class SomiPriorRequestManager : public somi::parallel::activemanager, public SomiLogger
{
public:
    SomiPriorRequestManager(int workers);

    ~SomiPriorRequestManager() override;

    bool processRequest(const somi::net::Address& callingAddress,
        const somi::net::Address& dstAddress,
        unsigned int fetchLimit,
        unsigned int findLimit,
        unsigned int exeDelay,
        const std::vector<somi::net::Address>& sources,
        somi::props::PriorEntry::ReqType reqType,
        const std::string& filterScript,
        std::unique_ptr<somi::data::object> src_mo,
        std::unique_ptr<somi::data::object> req);

private:
    std::list<std::unique_ptr<SomiPriorRequestParameters>> m_tasks;

    uint64_t m_time_check_slow_workers;

    void workBegin() override final;

    void manage() override final;

    void workDone() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t) override final;

    void checkServices();
};

#endif
