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

#include <somi/config.h>

#include <dcmtk/ofstd/ofdatime.h>
#include <dcmtk/dcmdata/dcspchrs.h>

#include <somi/hl7/llp.h>

namespace somi
{

namespace hl7
{

namespace net
{

std::string LLP::printData(const std::string& data)
{
    std::ostringstream ss;
    for (unsigned char c : data)
    {
        ss << std::hex << static_cast<int>(c) << " ";
    }
    return ss.str();
}

LLP::LLP()
: m_sending_app("NS-SOMI")
, m_sending_facility("SOMI")
, m_version("2.5")
, m_pcid("P")
, m_fsm_step(FSM::find_start_block)
{
    m_num_messages_recv = 0;

    m_SB = 0x0B;   // begin
    m_EB = 0x1C;   // end \034
    m_CR = 0x0D;   //\015
    m_EOL = 0x0A;  //
    m_is_hybrid = false;
}

LLP::~LLP()
{
}

void LLP::ack(const std::string& mcid, const Message& smsg, const char* rcode, const char* error_str)
{
    if (error_str)
    {
        _somiVLOG_DEBUG("LLP create error Ack %s", error_str)
    }

    auto ack = std::make_unique<Message>();

    // set sending app
    ack->set(Path(1, "MSH", 3, 1, 1), m_sending_app);
    // set sending facility
    ack->set(Path(1, "MSH", 4, 1, 1), m_sending_facility);

    // set current date/time
    OFDateTime dateTime;
    std::string strDate;

    dateTime.setCurrentDateTime();
    dateTime.getISOFormattedDateTime(strDate, true, false, false, false);

    ack->set(Path(1, "MSH", 7, 1, 1), strDate);

    // set message type
    ack->set(Path(1, "MSH", 9, 1, 1), "ACK");

    std::string eventID;
    eventID = smsg.toString(Path(1, "MSH", 9, 1, 2));

    if (eventID.length())
        ack->set(Path(1, "MSH", 9, 1, 2), eventID);

    // set message control id
    ack->set(Path(1, "MSH", 10, 1, 1), mcid);

    // set processing id
    ack->set(Path(1, "MSH", 11, 1, 1), m_pcid);

    // set message version
    std::string msg_ver = smsg.toString(Path(1, "MSH", 12));
    if (msg_ver.length() == 0)
        msg_ver = m_version;

    ack->set(Path(1, "MSH", 12), msg_ver);

    std::string src_mcid;

    src_mcid = smsg.toString(Path(1, "MSH", 10));

    ack->set(Path(1, "MSH", 5), smsg.toString(Path(1, "MSH", 3)));
    ack->set(Path(1, "MSH", 6), smsg.toString(Path(1, "MSH", 4)));
    ack->set(Path(1, "MSH", 3), smsg.toString(Path(1, "MSH", 5)));
    ack->set(Path(1, "MSH", 4), smsg.toString(Path(1, "MSH", 6)));

    // want to talk with requestor using his protocol delimiters
    ack->config(smsg.config());

    // set Acknowledgement Code
    std::string rc = rcode ? rcode : "AA";
    ack->set(Path(1, "MSA", 1), rc);

    if (error_str)
    {
        ack->set(Path(1, "ERR", 5, 1, 2), error_str);
    }

    // set message control id of ACKnowledged message
    if (src_mcid.length())
    {
        ack->set(Path(1, "MSA", 2), src_mcid);
    }

    _somiVLOG_DEBUG("add ACK %s for %s to queue", mcid.c_str(), src_mcid.c_str());

    m_acks.emplace_back(std::move(ack));
}

LLP::Result LLP::process(const char* data, size_t len)
{
    if (len == 0)
        return LLP::Result(LLP::Result::Status::illegal_call);

    switch (m_fsm_step)
    {
        case FSM::find_start_block:
        {
            // find HL7 start block symbol
            const char* ptr = reinterpret_cast<const char*>(memchr(data, m_SB, len));

            if (ptr != nullptr)
            {
                if (ptr != data)
                {
                    // SB is not at the beginning, so, first we have to skip "strange" initial block of the data
                    return LLP::Result(LLP::Result::Status::invalid_data, (size_t) (ptr - data));
                }
                // okay, we are ready to collect a message body and find <EB>
                m_fsm_step = FSM::find_end_block;

                return LLP::Result(LLP::Result::Status::processed, 1);
            }
            else
            {
                // no SB, skip everything
                return LLP::Result(LLP::Result::Status::invalid_data, len);
            }
        }
        case FSM::find_end_block:
        {
            // find HL7 end block symbol
            const char* ptr = reinterpret_cast<const char*>(memchr(data, m_EB, len));
            if (ptr == nullptr)
            {
                // no EB in current packet
                // collect data to current work buffer
                m_buffer.append(data, len);

                // FSM is stay in find_end_block
                return LLP::Result(LLP::Result::Status::processed, len);
            }
            else
            {
                // EB is detected

                // calculate a size of data according to EB position
                size_t part_len = (size_t) (ptr - data);

                // collect everything except EB
                m_buffer.append(data, part_len);

                if (debugLevelVerbosity())
                {
                    _somiLOG_DEBUG("HL7 Data in hex: " + printData(m_buffer));
                }

                m_fsm_step = FSM::skip_end_block_suffix;

                auto message = std::make_unique<Message>();
                if (!message->set(m_buffer))
                {
                    m_buffer.clear();
                    return LLP::Result(LLP::Result::Status::invalid_data, part_len + 1);
                }
                m_buffer.clear();

                // return parsed hl7 message and report number of processed bytes including final <EB>
                return LLP::Result(LLP::Result::Status::message_ready, part_len + 1, std::move(message));
            }
        }
        break;

        case FSM::skip_end_block_suffix:
        {
            if (*data == m_CR)
            {
                // good, return machine to start position
                m_fsm_step = FSM::find_start_block;

                // eat <CR>
                return LLP::Result(LLP::Result::Status::processed, 1);
            }
            else if (*data == m_SB)
            {
                m_fsm_step = FSM::find_start_block;

                // we return ZERO bytes is processed to stay on the same character !!!
                return LLP::Result(LLP::Result::Status::processed, 0);
            }
            else
            {
                // we received invalid suffix, it must be <CR>
                return LLP::Result(LLP::Result::Status::invalid_data, 1);
            }
        }
        break;
    }

    return LLP::Result(LLP::Result::Status::illegal_call, len);
}

// returns number of ACK messages ready to be sent
size_t LLP::numAcksAvail() const
{
    return m_acks.size();
}

// pull next (N)ACK from queue
std::string LLP::popAck()
{
    std::string s;

    if (m_acks.size())
    {
        std::string strMsg = m_acks.front()->toString();
        // cppcheck-suppress duplicateBranch
        if (m_is_hybrid)
        {
            // todo: add checksum calc etc for hllp
            s = m_SB + strMsg + m_EB + m_CR;
        }
        else
        {
            s = m_SB + strMsg + m_EB + m_CR;
        }
        m_acks.pop_front();
    }

    return s;
}

std::string LLP::makeMCID(uint64_t id)
{
    char msgid[32];

    snprintf(msgid, 32, "%010" PRIu64 "%010llu", id, (long long) time(0));

    return msgid;
}

}
}
}
