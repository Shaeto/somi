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

#include <somi/hl7/definition.h>
#include <dcmtk/ofstd/ofdatime.h>
#include <somi/hl7/message.h>
#include <somi/hl7/path.h>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>

namespace somi
{

namespace hl7
{

Definition::Definition(const std::string& version, const std::string& processingId)
: m_version(version)
, m_processingId(processingId)
{
    if (m_version.empty())
        m_version = "2.8";

    if (m_processingId.empty())
        m_processingId = "P";
}

Definition::Definition(const somi::hl7::Message& msg)
{
    m_version = messageVersion(msg);
    m_processingId = messageProcessingID(msg);
}

std::unique_ptr<somi::hl7::Message> Definition::newMessage(const std::string& controlID) const
{
    auto pmsg = std::make_unique<somi::hl7::Message>();
    if (pmsg.get() == nullptr)
        return pmsg;
    somi::hl7::Message& msg = *pmsg;

    messageVersion(msg, m_version);
    messageProcessingID(msg, m_processingId);
    messageControlID(msg, controlID);
    messageDateTime(msg);

    return pmsg;
}

void Definition::messageControlID(somi::hl7::Message& msg, const std::string& msg_id) const
{
    msg.set(Path(1, "MSH", 10, 1, 1), msg_id);
}

std::string Definition::messageControlID(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSH", 10, 1, 1));
}

void Definition::messageType(
    somi::hl7::Message& msg, const std::string& msg_code, const std::string& trigger_event, const std::string& msg_struct) const
{
    msg.set(Path(1, "MSH", 9, 1, 1), msg_code);
    msg.set(Path(1, "MSH", 9, 1, 2), trigger_event);
    msg.set(Path(1, "MSH", 9, 1, 3), msg_struct);
}

void Definition::messageType(somi::hl7::Message& msg, const std::tuple<std::string, std::string, std::string>& msgType) const
{
    messageType(msg, std::get<0>(msgType), std::get<1>(msgType), std::get<2>(msgType));
}

std::tuple<std::string, std::string, std::string> Definition::messageType(const somi::hl7::Message& msg) const
{
    return std::make_tuple(
        msg.toString(Path(1, "MSH", 9, 1, 1)), msg.toString(Path(1, "MSH", 9, 1, 2)), msg.toString(Path(1, "MSH", 9, 1, 3)));
}

void Definition::sendingApp(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSH", 3, 1, 1), value);
}

std::string Definition::sendingApp(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSH", 3, 1, 1));
}

void Definition::sendingFacility(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSH", 4, 1, 1), value);
}

std::string Definition::sendingFacility(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSH", 4, 1, 1));
}

void Definition::receivingApp(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSH", 5, 1, 1), value);
}

std::string Definition::receivingApp(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSH", 5, 1, 1));
}

void Definition::receivingFacility(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSH", 6, 1, 1), value);
}

std::string Definition::receivingFacility(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSH", 6, 1, 1));
}

void Definition::messageDateTime(somi::hl7::Message& msg) const
{
    OFDateTime dateTime;
    std::string strDate;

    dateTime.setCurrentDateTime();
    dateTime.getISOFormattedDateTime(strDate, true, false, false, false);

    msg.set(Path(1, "MSH", 7, 1, 1), strDate);
}

std::string Definition::messageDateTime(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSH", 7, 1, 1));
}

void Definition::messageProcessingID(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSH", 11, 1, 1), value);
}

std::string Definition::messageProcessingID(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSH", 11, 1, 1));
}

void Definition::messageVersion(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSH", 12, 1, 1), value);
}

std::string Definition::messageVersion(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSH", 12, 1, 1));
}

void Definition::acceptAcknowledgmentType(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSH", 15, 1, 1), value);
}

std::string Definition::acceptAcknowledgmentType(const somi::hl7::Message& msg) const
{
    using namespace std::literals;

    std::string r = msg.toString(Path(1, "MSH", 15, 1, 1));

    if (r != "AL"sv && r != "ER"sv && r != "NE"sv && r != "SU"sv)
        return ""s;

    return r;
}

void Definition::applicationAcknowledgmentType(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSH", 16, 1, 1), value);
}

std::string Definition::applicationAcknowledgmentType(const somi::hl7::Message& msg) const
{
    using namespace std::literals;

    std::string r = msg.toString(Path(1, "MSH", 16, 1, 1));

    if (r != "AL"sv && r != "ER"sv && r != "NE"sv && r != "SU"sv)
        return ""s;

    return r;
}

void Definition::acknowledgmentCode(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSA", 1), value);
}

std::string Definition::acknowledgmentCode(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSA", 1));
}

void Definition::origMessageControlID(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSA", 2), value);
}

std::string Definition::origMessageControlID(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSA", 2));
}

void Definition::textMessage(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "MSA", 3), value);
}

std::string Definition::textMessage(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "MSA", 3));
}

void Definition::errorCodeAndLocation(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "ERR", 1), value);
}

std::string Definition::errorCodeAndLocation(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "ERR", 1));
}

void Definition::errorSeverity(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "ERR", 4), value);
}

std::string Definition::errorSeverity(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "ERR", 4));
}

void Definition::errorDiagnosticInfo(somi::hl7::Message& msg, const std::string& value) const
{
    msg.set(Path(1, "ERR", 7), value);
}

std::string Definition::errorDiagnosticInfo(const somi::hl7::Message& msg) const
{
    return msg.toString(Path(1, "ERR", 7));
}

}
}
