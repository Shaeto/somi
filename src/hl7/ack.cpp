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

#include <somi/hl7/ack.h>
#include <somi/hl7/definition.h>

namespace somi
{

namespace hl7
{
class Message;

ACK::ACK(const somi::hl7::Message& msg) : ACK(somi::hl7::Definition(msg), msg)
{
}

ACK::ACK(const somi::hl7::Definition& def, const somi::hl7::Message& msg) : m_messageType(def.messageType(msg))
{
    if (std::get<0>(m_messageType) == "ACK" && std::get<2>(m_messageType) == "ACK")
    {
        m_strAcknowledgmentCode = def.acknowledgmentCode(msg);
        m_strOrigMessageControlID = def.origMessageControlID(msg);
        m_strTextMessage = def.textMessage(msg);

        if (m_strAcknowledgmentCode != "AA")
        {
            m_strErrorCodeAndLocation = def.errorCodeAndLocation(msg);
            m_strErrorSeverity = def.errorSeverity(msg);
            m_strErrorDiagnosticInfo = def.errorDiagnosticInfo(msg);
        }
    }
}

ACK::ACK(const std::string& triggerEvent,
    const std::string& origMessageControlID,
    const std::string& acknowledgmentCode,
    const std::string& textMessage)
: m_messageType(std::make_tuple("ACK", triggerEvent, "ACK"))
, m_strAcknowledgmentCode(acknowledgmentCode)
, m_strOrigMessageControlID(origMessageControlID)
, m_strTextMessage(textMessage)
{
}

bool ACK::isValidACK(std::string_view triggerEvent) const
{
    // проверяем что тип сообщения ACK^<Trigger>^ACK
    return std::get<0>(m_messageType) == "ACK" && std::get<2>(m_messageType) == "ACK"
        && (triggerEvent.empty() || triggerEvent == std::get<1>(m_messageType));
}

const std::string& ACK::getAcknowledgmentCode() const
{
    return m_strAcknowledgmentCode;
}

const std::string ACK::getAcknowledgmentCodeReason() const
{
    // TODO: следует собирать данные по разным полям в зависимости от версии документа
    std::string reason = getTextMessage();
    return reason;
}

const std::string& ACK::getOrigMessageControlID() const
{
    return m_strOrigMessageControlID;
}

const std::string& ACK::getTextMessage() const
{
    return m_strTextMessage;
}

const std::string& ACK::getErrorCodeAndLocation() const
{
    return m_strErrorCodeAndLocation;
}

const std::string& ACK::getErorSeverity() const
{
    return m_strErrorSeverity;
}

const std::string& ACK::getErrorDiagnosticInfo() const
{
    return m_strErrorDiagnosticInfo;
}

void ACK::toMessage(const somi::hl7::Definition& def, somi::hl7::Message& ack) const
{
    def.messageType(ack, m_messageType);
    def.origMessageControlID(ack, m_strOrigMessageControlID);

    if (m_strAcknowledgmentCode.length())
    {
        def.acknowledgmentCode(ack, m_strAcknowledgmentCode);
    }
    else
        def.acknowledgmentCode(ack, "AA");

    if (m_strTextMessage.length())
        def.textMessage(ack, m_strTextMessage);

    if (m_strErrorCodeAndLocation.length())
        def.errorCodeAndLocation(ack, m_strErrorCodeAndLocation);

    if (m_strErrorSeverity.length())
        def.errorSeverity(ack, m_strErrorSeverity);

    if (m_strErrorDiagnosticInfo.length())
        def.errorDiagnosticInfo(ack, m_strErrorDiagnosticInfo);
}

}
}