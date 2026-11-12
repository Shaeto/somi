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

#ifndef NSSOMI_HL7_NETWORK_MLLP_H
#define NSSOMI_HL7_NETWORK_MLLP_H

#include <somi/net/connection.h>
#include <somi/hl7/message.h>
#include <somi/deque.h>

#include <string>
#include <string_view>
#include <functional>
#include <istream>

namespace somi
{

namespace hl7
{

namespace net
{

class MLLP
{
public:
    MLLP();

    // send an HL7 message using user's specific configuration
    OFCondition send(somi::net::Connection& con,
        const somi::hl7::Message& msg,
        const somi::hl7::MessageConfig& config,
        const std::function<void(std::string_view)>& fRawDataReader = nullptr) const;

    // receive an HL7 message
    OFCondition recv(somi::net::Connection& con,
        std::unique_ptr<somi::hl7::Message>& rsp,
        const std::function<void(bool, std::string_view)>& fRawDataReader = nullptr) const;

    // write an HL7 message to output string using user's specific configuration
    OFCondition write(std::string& out, const somi::hl7::Message& msg, const somi::hl7::MessageConfig& config) const;

    // write an HL7 message to output stream using user's specific configuration
    OFCondition write(std::ostream& io, const somi::hl7::Message& msg, const somi::hl7::MessageConfig& config) const;

    // convert an HL7 message to output string using message own configuration
    OFCondition write(std::string& out, const somi::hl7::Message& msg) const
    {
        return write(out, msg, msg.config());
    }

    // write an HL7 message to output stream using message own configuration
    OFCondition write(std::ostream& io, const somi::hl7::Message& msg) const
    {
        return write(io, msg, msg.config());
    }

private:
    enum class FSM
    {
        find_start_block,      // find start of message
        find_end_block,        // collect the message body and wait for end of message symbol
        skip_end_block_suffix  // skip EB suffix symbol
    };

    struct Context
    {
        Context()
        {
            reset();
        }

        void reset()
        {
            rqueue.clear();
            message.reset();
            status = Status::invalid_data;
            step = FSM::find_start_block;
            size = 0;
        }

        // Context current status
        enum class Status
        {
            invalid_data,
            invalid_message,
            data_processed,
            want_more_data,
            message_ready
        } status;

        // FSM active state
        FSM step;
        // number of bytes processed
        size_t size;
        /// buffer for input data
        somi::dequeue rqueue;
        // container for resulting HL7 message
        std::unique_ptr<somi::hl7::Message> message;
    };

    // receive an HL7 message, multi-pass method
    OFCondition recv(Context& ctx) const;

private:
    /// MLLP configuration

    // carriage return symbol
    char m_CR;
    // start block symbol
    char m_SB;
    // end block symbol
    char m_EB;
};

}
}
}
#endif  /// NSSOMI_HL7_NETWORK_MLLP_H