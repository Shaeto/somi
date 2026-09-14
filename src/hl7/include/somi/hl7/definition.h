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