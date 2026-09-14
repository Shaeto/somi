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

#ifndef NSSOMI_HL7_NETWORK_ACK_H
#define NSSOMI_HL7_NETWORK_ACK_H

#include <somi/hl7/message.h>
#include <somi/hl7/definition.h>
#include <string>
#include <tuple>
#include <string_view>

namespace somi
{

namespace hl7
{
class Definition;

class ACK
{
public:
    // initialize from ACK message
    ACK(const somi::hl7::Message& msg);

    // initialize from HL7 definition and ACK message
    ACK(const somi::hl7::Definition& def, const somi::hl7::Message& msg);

    // initialize from parameters
    ACK(const std::string& eventEvent, const std::string& origMessageID, const std::string& acknowledgmentCode);

    /** initialize from parameters
     * @param triggerEvent - trigger event from original message
     * @param origMessageControlID - original message control identifier
     * @param acknowledgmentCode - acknowledgment code
     * @param textMessage - text message explaining acknowledgment code
     */
    ACK(const std::string& triggerEvent,
        const std::string& origMessageControlID,
        const std::string& acknowledgmentCode,
        const std::string& textMessage);

    // MSH-9 (Message Type) is set to ack (ACK^A01^ACK)
    bool isValidACK(std::string_view triggerEvent = "") const;

    // get MSA-1 (Acknowledgment Code)
    // - AA (Application Accept): Message processed successfully
    // - AE (Application Error): Message received, but error occurred
    // - AR (Application Reject): Message rejected (e.g., wrong version)
    const std::string& getAcknowledgmentCode() const;

    // get textual explanation for the Acknowledgment Code
    const std::string getAcknowledgmentCodeReason() const;

    // get MSA-2 (Message Control ID)
    // Contains the same ID as MSH-10 of the original message,
    // allowing the sender to map the response to the request
    const std::string& getOrigMessageControlID() const;

    // get MSA-3 (Text Message)
    // Optional text providing more details
    const std::string& getTextMessage() const;

    /// ERR-1 (Error Code And Location)
    const std::string& getErrorCodeAndLocation() const;

    // get ERR-4 (Severity)
    // Indicates error severity (I=Information, W=Warning, E=Error)
    const std::string& getErorSeverity() const;

    // get ERR-7 (Diagnostic Info)
    // Provides specific details about the error
    const std::string& getErrorDiagnosticInfo() const;

    // write ACK fields to provided Message
    void toMessage(const somi::hl7::Definition& def, somi::hl7::Message& ack) const;

protected:
private:
    /// MSH-9 (Message Type)
    std::tuple<std::string, std::string, std::string> m_messageType;

    /// MSA-1 (Acknowledgment Code)
    std::string m_strAcknowledgmentCode;

    /// MSA-2 (Message Control ID)
    std::string m_strOrigMessageControlID;

    /// MSA-3 (Text Message)
    std::string m_strTextMessage;

    /// ERR-1 (Error Code And Location)
    std::string m_strErrorCodeAndLocation;

    /// ERR-4 (Severity)
    std::string m_strErrorSeverity;

    /// ERR-7 (Diagnostic Info)
    std::string m_strErrorDiagnosticInfo;
};

}
}
#endif  /// NSSOMI_HL7_NETWORK_ACK_H