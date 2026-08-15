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
