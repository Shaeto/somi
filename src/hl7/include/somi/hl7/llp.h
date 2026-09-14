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

#ifndef NSSOMI_HL7_MLLP_HLLP_PROTOCOL_H
#define NSSOMI_HL7_MLLP_HLLP_PROTOCOL_H

#include <memory>

#include <somi/hl7/message.h>
#include <somi/logfactory.h>

namespace somi
{

namespace hl7
{

namespace net
{

class LLP : public SomiLogger
{
public:
    LLP();

    ~LLP() override;

    struct Result
    {
    public:
        enum class Status
        {
            processed,
            invalid_data,
            illegal_call,
            message_ready,
        } status;
        size_t bytes_processed;
        std::unique_ptr<somi::hl7::Message> message;

        Result(Status s) : status(s), bytes_processed(0)
        {
        }
        Result(Status s, size_t b) : status(s), bytes_processed(b)
        {
        }
        Result(Status s, size_t b, std::unique_ptr<somi::hl7::Message> msg)
        : status(s)
        , bytes_processed(b)
        , message(std::move(msg))
        {
        }
    };

    Result process(const char* data, size_t len);

    size_t numAcksAvail() const;

    std::string popAck();

    // make HL7 message identifier using external unique number
    static std::string makeMCID(uint64_t id);

    unsigned int getNumMessagesRecv() const
    {
        return m_num_messages_recv;
    }

    // put HL7 Acknowledgement Message to queue
    void ack(
        const std::string& mcid, const somi::hl7::Message& smsg, const char* rcode = nullptr, const char* error_str = nullptr);

protected:
    enum class FSM
    {
        find_start_block,      // find start of message
        find_end_block,        // collect the message body and wait for end of message symbol
        skip_end_block_suffix  // skip EB suffix symbol
    };

private:
    std::string printData(const std::string& data);

private:
    bool m_is_hybrid;

    // end of line symbol
    char m_EOL;
    // carriage return symbol
    char m_CR;
    // start block symbol
    char m_SB;
    // end block symbol
    char m_EB;

    // sending application name
    std::string m_sending_app;
    // sending facility
    std::string m_sending_facility;
    // version id
    std::string m_version;
    // processing id (D - Debugging, T- Training, P- Production)
    std::string m_pcid;

    FSM m_fsm_step;

    std::string m_buffer;

    std::list<std::unique_ptr<somi::hl7::Message>> m_acks;

    unsigned int m_num_messages_recv;
};

}
}
}

#endif
