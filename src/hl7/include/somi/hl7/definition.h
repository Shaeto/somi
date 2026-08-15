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

#ifndef NSSOMI_HL7_MESSAGE_DEFINITION_H
#define NSSOMI_HL7_MESSAGE_DEFINITION_H

#include <somi/hl7/message.h>

#include <string>
#include <tuple>
#include <memory>

namespace somi
{

namespace hl7
{

// класс обращения с HL7 сообщениями согласно стандарту определения
class Definition
{
public:
    Definition(const std::string& version, const std::string& processingId);

    explicit Definition(const somi::hl7::Message& msg);

    const std::string& version() const
    {
        return m_version;
    }

    const std::string& processingId() const
    {
        return m_processingId;
    }

    std::unique_ptr<somi::hl7::Message> newMessage(const std::string& controlID) const;

    void messageControlID(somi::hl7::Message& msg, const std::string& msg_id) const;
    std::string messageControlID(const somi::hl7::Message& msg) const;

    void messageType(somi::hl7::Message& msg,
        const std::string& msg_code,
        const std::string& trigger_event,
        const std::string& msg_struct) const;
    void messageType(somi::hl7::Message& msg, const std::tuple<std::string, std::string, std::string>& msgType) const;
    std::tuple<std::string, std::string, std::string> messageType(const somi::hl7::Message& msg) const;

    void sendingApp(somi::hl7::Message& msg, const std::string& value) const;
    std::string sendingApp(const somi::hl7::Message& msg) const;

    void sendingFacility(somi::hl7::Message& msg, const std::string& value) const;
    std::string sendingFacility(const somi::hl7::Message& msg) const;

    void receivingApp(somi::hl7::Message& msg, const std::string& value) const;
    std::string receivingApp(const somi::hl7::Message& msg) const;

    void receivingFacility(somi::hl7::Message& msg, const std::string& value) const;
    std::string receivingFacility(const somi::hl7::Message& msg) const;

    void messageDateTime(somi::hl7::Message& msg) const;
    std::string messageDateTime(const somi::hl7::Message& msg) const;

    void messageProcessingID(somi::hl7::Message& msg, const std::string& value) const;
    std::string messageProcessingID(const somi::hl7::Message& msg) const;

    void messageVersion(somi::hl7::Message& msg, const std::string& value) const;
    std::string messageVersion(const somi::hl7::Message& msg) const;

    // MSH-15 (Accept Acknowledgment Type)
    // Dictates when sender expects Accept ACK (AL=Always, NE=Never, ER=Error/Reject)
    void acceptAcknowledgmentType(somi::hl7::Message& msg, const std::string& value) const;
    std::string acceptAcknowledgmentType(const somi::hl7::Message& msg) const;

    // MSH-16 (Application Acknowledgment Type)
    // Dictates when sender expects Application ACK (AL, NE, ER)
    void applicationAcknowledgmentType(somi::hl7::Message& msg, const std::string& value) const;
    std::string applicationAcknowledgmentType(const somi::hl7::Message& msg) const;

    void origMessageControlID(somi::hl7::Message& msg, const std::string& value) const;
    std::string origMessageControlID(const somi::hl7::Message& msg) const;

    void acknowledgmentCode(somi::hl7::Message& msg, const std::string& value) const;
    std::string acknowledgmentCode(const somi::hl7::Message& msg) const;

    void textMessage(somi::hl7::Message& msg, const std::string& value) const;
    std::string textMessage(const somi::hl7::Message& msg) const;

    void errorCodeAndLocation(somi::hl7::Message& msg, const std::string& value) const;
    std::string errorCodeAndLocation(const somi::hl7::Message& msg) const;

    void errorSeverity(somi::hl7::Message& msg, const std::string& value) const;
    std::string errorSeverity(const somi::hl7::Message& msg) const;

    void errorDiagnosticInfo(somi::hl7::Message& msg, const std::string& value) const;
    std::string errorDiagnosticInfo(const somi::hl7::Message& msg) const;

protected:
private:
    std::string m_version;
    std::string m_processingId;
};

}
}
#endif  /// NSSOMI_HL7_MESSAGE_DEFINITION_H