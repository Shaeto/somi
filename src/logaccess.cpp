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

#include <somi/logfactory.h>
#include <somi/logaccess.h>
#include <time.h>
#include <somi/global_logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <functional>
#include <string>
#include <utility>

SomiResourceAccessLogger::SomiResourceAccessLogger()
{
    m_dicomAccessLog = getLogStorageFactory()->getLogStorage(SOMI_DICOMACCESS_LOG);
    if (m_dicomAccessLog)
    {
        m_dicomAccessLog->cfgUseFilter(false);
        m_dicomAccessLog->cfgWriteLevel(false);
        m_dicomAccessLog->cfgWriteModule(false);
    }

    m_hl7AccessLog = getLogStorageFactory()->getLogStorage(SOMI_HL7ACCESS_LOG);
    if (m_hl7AccessLog)
    {
        m_hl7AccessLog->cfgUseFilter(false);
        m_hl7AccessLog->cfgWriteLevel(false);
        m_hl7AccessLog->cfgWriteModule(false);
    }

    m_studySentLog = getLogStorageFactory()->getLogStorage(SOMI_STUDIESSENT_LOG);
    if (m_studySentLog)
    {
        m_studySentLog->cfgUseFilter(false);
        m_studySentLog->cfgWriteLevel(false);
        m_studySentLog->cfgWriteModule(false);
    }

    m_studyRecvLog = getLogStorageFactory()->getLogStorage(SOMI_STUDIESRECV_LOG);
    if (m_studyRecvLog)
    {
        m_studyRecvLog->cfgUseFilter(false);
        m_studyRecvLog->cfgWriteLevel(false);
        m_studyRecvLog->cfgWriteModule(false);
    }

    m_monitorLog = getLogStorageFactory()->getLogStorage(SOMI_DICOM_MONITOR_LOG);
    if (m_monitorLog)
    {
        m_monitorLog->cfgUseFilter(false);
        m_monitorLog->cfgWriteLevel(false);
        m_monitorLog->cfgWriteModule(false);
    }

    m_dcmnetLog = getLogStorageFactory()->getLogStorage(SOMI_DCMINOUT_LOG);
    if (m_dcmnetLog)
    {
        m_dcmnetLog->cfgUseFilter(false);
        m_dcmnetLog->cfgWriteLevel(false);
        m_dcmnetLog->cfgWriteModule(false);
    }

    m_hl7netLog = getLogStorageFactory()->getLogStorage(SOMI_HL7INOUT_LOG);
    if (m_hl7netLog)
    {
        m_hl7netLog->cfgUseFilter(false);
        m_hl7netLog->cfgWriteLevel(false);
        m_hl7netLog->cfgWriteModule(false);
    }
}

SomiResourceAccessLogger::~SomiResourceAccessLogger()
{
}

void SomiResourceAccessLogger::OnDicomInStart(const somi::net::DicomSession& session) const
{
    m_dcmnetLog->writeVMessage(DELL_informational,
        DELL_default,
        NULL,
        0,
        { { "DIR", "IN" },
            { "EVENT", "BEGIN" },
            { "CID", std::to_string(session.cid()) },
            { "-SRCAE", session.callingAE() },
            { "-SRCHOST", session.callingHost() },
            { "-DSTAE", session.calledAE() },
            { "-DSTHOST", session.calledHost() },
            { "-DSTPORT", session.calledAddress().port().toString() } },
        "{%s:%s} -> {%s:%s:%d}",
        session.callingHost().c_str(),
        session.callingAE().c_str(),
        session.calledAE().c_str(),
        session.calledHost().c_str(),
        session.calledPort());
}

void SomiResourceAccessLogger::OnDicomInEnd(const somi::net::DicomSession& session) const
{
    m_dcmnetLog->writeVMessage(DELL_informational,
        DELL_default,
        NULL,
        0,
        { { "DIR", "IN" },
            { "EVENT", "END" },
            { "CID", std::to_string(session.cid()) },
            { "-SRCAE", session.callingAE() },
            { "-SRCHOST", session.callingHost() },
            { "-DSTAE", session.calledAE() },
            { "-DSTHOST", session.calledHost() },
            { "-DSTPORT", session.calledAddress().port().toString() } },
        "{%s:%s} -> {%s:%s:%d}",
        session.callingHost().c_str(),
        session.callingAE().c_str(),
        session.calledAE().c_str(),
        session.calledHost().c_str(),
        session.calledPort());
}

void SomiResourceAccessLogger::OnDicomOutStart(const somi::net::DicomSession& session) const
{
    m_dcmnetLog->writeVMessage(DELL_informational,
        DELL_default,
        NULL,
        0,
        { { "DIR", "OUT" },
            { "EVENT", "BEGIN" },
            { "CID", std::to_string(session.cid()) },
            { "-SRCAE", session.callingAE() },
            { "-SRCHOST", session.callingHost() },
            { "-DSTAE", session.calledAE() },
            { "-DSTHOST", session.calledHost() },
            { "-DSTPORT", session.calledAddress().port().toString() } },
        "{%s:%s} -> {%s:%s:%d}",
        session.callingHost().c_str(),
        session.callingAE().c_str(),
        session.calledAE().c_str(),
        session.calledHost().c_str(),
        session.calledPort());
}

void SomiResourceAccessLogger::OnDicomOutEnd(const somi::net::DicomSession& session) const
{
    m_dcmnetLog->writeVMessage(DELL_informational,
        DELL_default,
        NULL,
        0,
        { { "DIR", "OUT" },
            { "EVENT", "END" },
            { "CID", std::to_string(session.cid()) },
            { "-SRCAE", session.callingAE() },
            { "-SRCHOST", session.callingHost() },
            { "-DSTAE", session.calledAE() },
            { "-DSTHOST", session.calledHost() },
            { "-DSTPORT", session.calledAddress().port().toString() } },
        "{%s:%s} -> {%s:%s:%d}",
        session.callingHost().c_str(),
        session.callingAE().c_str(),
        session.calledAE().c_str(),
        session.calledHost().c_str(),
        session.calledPort());
}

void SomiResourceAccessLogger::OnHL7In(const somi::net::HL7Session& session)
{
    m_hl7netLog->writeVMessage(DELL_informational,
        DELL_default,
        NULL,
        0,
        { { "DIR", "IN" },
            { "CID", std::to_string(session.cid()) },
            { "-SRCHOST", session.callingHost() },
            { "-DSTHOST", session.calledHost() },
            { "-DSTPORT", session.calledAddress().port().toString() } },
        "%s -> %s:%d",
        session.callingHost().c_str(),
        session.calledHost().c_str(),
        session.calledPort());
}

void SomiResourceAccessLogger::OnHL7Out(const somi::net::HL7Session& session)
{
    m_hl7netLog->writeVMessage(DELL_informational,
        DELL_default,
        NULL,
        0,
        { { "DIR", "OUT" },
            { "CID", std::to_string(session.cid()) },
            { "-DSTHOST", session.calledHost() },
            { "-DSTPORT", session.calledAddress().port().toString() } },
        "->%s:%d",
        session.calledHost().c_str(),
        session.calledPort());
}

void SomiResourceAccessLogger::OnStudyRecv(const somi::net::DicomSession& session,
    [[maybe_unused]] const std::string& storage,
    const std::string& study_uid,
    const std::string& study_acc,
    [[maybe_unused]] unsigned long data_size)
{
    if (m_studyRecvLog)
    {
        m_studyRecvLog->writeVMessage(DELL_informational,
            DELL_default,
            NULL,
            0,
            { { "DIR", "IN" },
                { "CID", std::to_string(session.cid()) },
                { "-SRCAE", session.callingAE() },
                { "-SRCHOST", session.callingHost() },
                { "-DSTAE", session.calledAE() },
                { "-DSTHOST", session.calledHost() },
                { "-DSTPORT", session.calledAddress().port().toString() } },
            "%s \"%s\" \"%s\" \"%s\" %d \"%s\" \"%s\"",
            session.callingHost().c_str(),
            session.callingAE().c_str(),
            session.calledAE().c_str(),
            session.calledHost().c_str(),
            session.calledPort(),
            study_uid.c_str(),
            study_acc.c_str());
    }
}

void SomiResourceAccessLogger::OnStudySent(const somi::net::DicomSession& session,
    [[maybe_unused]] const std::string& storage,
    const std::string& study_uid,
    const std::string& study_acc,
    [[maybe_unused]] unsigned long data_size)
{
    if (m_studySentLog)
    {
        m_studySentLog->writeVMessage(DELL_informational,
            DELL_default,
            NULL,
            0,
            { { "DIR", "OUT" },
                { "CID", std::to_string(session.cid()) },
                { "-SRCAE", session.callingAE() },
                { "-SRCHOST", session.callingHost() },
                { "-DSTAE", session.calledAE() },
                { "-DSTHOST", session.calledHost() },
                { "-DSTPORT", session.calledAddress().port().toString() } },
            "\"%s\" %s \"%s\" %d \"%s\" \"%s\"",
            session.callingAE().c_str(),
            session.calledHost().c_str(),
            session.calledAE().c_str(),
            session.calledPort(),
            study_uid.c_str(),
            study_acc.c_str());
    }
}

void SomiResourceAccessLogger::OnDicomAccess(const somi::net::DicomSession& session,
    const std::string& command,
    bool bSucc,
    [[maybe_unused]] unsigned long data_size,
    const char* addInfo)
{
    if (m_dicomAccessLog)
    {
        if (!addInfo)
        {
            m_dicomAccessLog->writeVMessage(DELL_informational,
                DELL_default,
                NULL,
                0,
                { { "DIR", "IN" },
                    { "CID", std::to_string(session.cid()) },
                    { "CMD", command },
                    { "-STATUS", (bSucc ? "OK" : "FAILED") },
                    { "-SRCAE", session.callingAE() },
                    { "-SRCHOST", session.callingHost() },
                    { "-DSTAE", session.calledAE() },
                    { "-DSTHOST", session.calledHost() },
                    { "-DSTPORT", session.calledAddress().port().toString() } },
                "%s \"%s\" \"%s\" \"%s\" %d %s %s",
                session.callingHost().c_str(),
                session.callingAE().c_str(),
                session.calledAE().c_str(),
                session.calledHost().c_str(),
                session.calledPort(),
                command.c_str(),
                (bSucc ? " SUCC" : " FAILED"));
        }
        else
        {
            m_dicomAccessLog->writeVMessage(DELL_informational,
                DELL_default,
                NULL,
                0,
                { { "", addInfo },
                    { "DIR", "IN" },
                    { "CID", std::to_string(session.cid()) },
                    { "-STATUS", (bSucc ? "OK" : "FAILED") },
                    { "-SRCAE", session.callingAE() },
                    { "-SRCHOST", session.callingHost() },
                    { "-DSTAE", session.calledAE() },
                    { "-DSTHOST", session.calledHost() },
                    { "-DSTPORT", session.calledAddress().port().toString() } },
                "%s \"%s\" \"%s\" \"%s\" %d %s %s {%s}",
                session.callingHost().c_str(),
                session.callingAE().c_str(),
                session.calledAE().c_str(),
                session.calledHost().c_str(),
                session.calledPort(),
                command.c_str(),
                (bSucc ? " SUCC" : " FAILED"),
                addInfo);
        }
    }
}

void SomiResourceAccessLogger::OnDicomMonitor(const somi::net::DicomSession& session, bool result)
{
    if (m_monitorLog)
    {
        m_monitorLog->writeVMessage(DELL_informational,
            DELL_default,
            NULL,
            0,
            { { "DIR", "OUT" },
                { "CID", std::to_string(session.cid()) },
                { "-STATUS", (result ? "OK" : "FAILED") },
                { "-SRCAE", session.callingAE() },
                { "-SRCHOST", session.callingHost() },
                { "-DSTAE", session.calledAE() },
                { "-DSTHOST", session.calledHost() },
                { "-DSTPORT", session.calledAddress().port().toString() } },
            "\"%s\" %s \"%s\" %d %s",
            session.callingAE().c_str(),
            session.calledHost().c_str(),
            session.calledAE().c_str(),
            session.calledPort(),
            result ? "OK" : "FAILED");
    }
}

void SomiResourceAccessLogger::OnHL7Access(
    const somi::net::HL7Session& session, bool bSucc, [[maybe_unused]] unsigned long data_size, const char* addInfo)
{
    if (m_hl7AccessLog)
    {
        if (!addInfo || !*addInfo)
        {
            m_hl7AccessLog->writeVMessage(DELL_informational,
                DELL_default,
                NULL,
                0,
                { { "DIR", "IN" },
                    { "CID", std::to_string(session.cid()) },
                    { "-SRCHOST", session.callingHost() },
                    { "-DSTHOST", session.calledHost() },
                    { "-DSTPORT", session.calledAddress().port().toString() } },
                "\"%s\" \"%s\" %d %s",
                session.callingHost().c_str(),
                session.calledHost().c_str(),
                session.calledPort(),
                (bSucc ? "SUCC" : "FAILED"));
        }
        else
        {
            m_hl7AccessLog->writeVMessage(DELL_informational,
                DELL_default,
                NULL,
                0,
                { { "", addInfo },
                    { "DIR", "IN" },
                    { "CID", std::to_string(session.cid()) },
                    { "-SRCHOST", session.callingHost() },
                    { "-DSTHOST", session.calledHost() },
                    { "-DSTPORT", session.calledAddress().port().toString() } },
                "\"%s\" \"%s\" %d %s {%s}",
                session.callingHost().c_str(),
                session.calledHost().c_str(),
                session.calledPort(),
                (bSucc ? "SUCC" : "FAILED"),
                addInfo);
        }
    }
}
