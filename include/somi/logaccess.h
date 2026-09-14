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

#ifndef NSSOMI_LOG_ACCESS_H
#define NSSOMI_LOG_ACCESS_H

#include <somi/interface/logger.h>

class SomiLogStorage;

class SomiResourceAccessLogger : public somi::log::IAccessLogger
{
public:
    SomiResourceAccessLogger();

    ~SomiResourceAccessLogger() override;

    void OnDicomInStart(const somi::net::DicomSession& session) const override;
    void OnDicomInEnd(const somi::net::DicomSession& session) const override;

    void OnDicomOutStart(const somi::net::DicomSession& session) const override;
    void OnDicomOutEnd(const somi::net::DicomSession& session) const override;

    void OnHL7In(const somi::net::HL7Session& session);

    void OnHL7Out(const somi::net::HL7Session& session);

    void OnStudyRecv(const somi::net::DicomSession& session,
        const std::string& storage,
        const std::string& study_uid,
        const std::string& study_acc,
        unsigned long data_size = 0);

    void OnStudySent(const somi::net::DicomSession& session,
        const std::string& storage,
        const std::string& study_uid,
        const std::string& study_acc,
        unsigned long data_size = 0);

    void OnDicomAccess(const somi::net::DicomSession& session,
        const std::string& command,
        bool bSucc,
        unsigned long data_size = 0,
        const char* addInfo = NULL);

    void OnDicomMonitor(const somi::net::DicomSession& session, bool result);

    void OnHL7Access(const somi::net::HL7Session& session, bool bSucc, unsigned long data_size = 0, const char* addInfo = NULL);

private:
    SomiLogStorage* m_dicomAccessLog;
    SomiLogStorage* m_hl7AccessLog;
    SomiLogStorage* m_studySentLog;
    SomiLogStorage* m_studyRecvLog;
    SomiLogStorage* m_monitorLog;
    SomiLogStorage* m_dcmnetLog;
    SomiLogStorage* m_hl7netLog;
};

#endif  // NSSOMI_LOG_ACCESS_H
