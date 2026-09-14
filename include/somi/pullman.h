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

#ifndef NSSOMI_DICOM_STUDY_PULLER_H
#define NSSOMI_DICOM_STUDY_PULLER_H

#include <list>
#include <mutex>

#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/assoc.h>

#include <somi/parallel/worker.h>
#include <somi/enums.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/dicom/scu.h>

#include <somi/properties/priorentry.h>

#define DICOM_PULLER_WORKER_TIME_LIMIT 60 * 60

class SomiDicomStudyPullerRequestParameters : public SomiLogger
{
public:
    SomiDicomStudyPullerRequestParameters(const std::string& studyUID,
        std::unordered_map<std::string, int> sopClasses,
        somi::net::Address callingAddress,
        somi::net::Address dstAddress,
        somi::net::Address srcAddress,
        somi::props::PriorEntry::ReqType reqType);

    ~SomiDicomStudyPullerRequestParameters() override;

    void setStudySOPClasses(std::unordered_map<std::string, int> classes);

    const std::string& getStudyUID() const
    {
        return m_studyUID;
    }

    const std::unordered_map<std::string, int>& getStudySOPClasses() const
    {
        return m_studySOPClasses;
    }

    const somi::net::Address& getCallingAddress() const
    {
        return m_callingAddress;
    }

    const somi::net::Address& getSrcAddress() const
    {
        return m_srcAddress;
    }

    const somi::net::Address& getDstAddress() const
    {
        return m_dstAddress;
    }

    std::unique_ptr<somi::dicom::scu> getSCU() const;

    const std::string& getName() const
    {
        return m_name;
    }

    somi::props::PriorEntry::ReqType getReqType() const
    {
        return m_reqType;
    }

    void setReqType(somi::props::PriorEntry::ReqType value)
    {
        m_reqType = value;
    }

protected:
private:
    // study uid
    std::string m_studyUID;

    // list of sops/syntaxes
    std::unordered_map<std::string, int> m_studySOPClasses;

    somi::net::Address m_callingAddress;
    somi::net::Address m_srcAddress;
    somi::net::Address m_dstAddress;

    std::string m_name;

    somi::props::PriorEntry::ReqType m_reqType;
};

class SomiDicomStudyPullerRequestWorker : public somi::parallel::worker, public SomiLogger
{
public:
    SomiDicomStudyPullerRequestWorker(uint64_t worker_id, std::unique_ptr<SomiDicomStudyPullerRequestParameters> params);

    ~SomiDicomStudyPullerRequestWorker() override;

    std::unique_ptr<SomiDicomStudyPullerRequestParameters>& getParameters()
    {
        return m_params;
    }

protected:
private:
    std::unique_ptr<SomiDicomStudyPullerRequestParameters> m_params;

    void run() override final;
};

class SomiDicomStudyPullerRequestManager : public somi::parallel::activemanager, public SomiLogger
{
public:
    SomiDicomStudyPullerRequestManager(unsigned int max_workers);

    ~SomiDicomStudyPullerRequestManager() override;

    bool pullStudy(const std::string& studyUID,
        std::unordered_map<std::string, int> sopClasses,
        uint64_t cid,
        somi::net::Address callingAddress,
        somi::net::Address dstAddress,
        somi::net::Address srcAddress,
        somi::props::PriorEntry::ReqType reqType);

private:
    uint64_t m_time_check_slow_workers;

    std::list<std::unique_ptr<SomiDicomStudyPullerRequestParameters>> m_tasks;

    void workBegin() override final;

    void manage() override final;

    void workDone() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t) override final;
};

#endif
