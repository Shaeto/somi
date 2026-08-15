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
        std::function<void(std::string_view)> fRawDataReader = nullptr) const;

    // receive an HL7 message
    OFCondition recv(somi::net::Connection& con,
        std::unique_ptr<somi::hl7::Message>& rsp,
        std::function<void(bool, std::string_view)> fRawDataReader = nullptr) const;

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