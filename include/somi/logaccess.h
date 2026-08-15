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
