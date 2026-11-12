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

#include <somi/error.h>
#include <somi/net/error.h>
#include <somi/hl7/error.h>
#include <somi/hl7/mllp.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oferror.h>
#include <errno.h>
#include <string.h>
#include <sys/types.h>
#include <somi/deque.h>
#include <somi/hl7/message.h>
#include <somi/net/connection.h>
#include <exception>
#include <functional>
#include <memory>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

namespace somi
{

namespace hl7
{

namespace net
{

MLLP::MLLP()
{
    m_SB = 0x0B;  // begin
    m_EB = 0x1C;  // end \034
    m_CR = 0x0D;  //\015
}

OFCondition MLLP::write(std::string& out, const somi::hl7::Message& msg, const somi::hl7::MessageConfig& config) const
{
    out = m_SB + msg.toString(config) + m_EB + m_CR;

    return EC_Normal;
}

OFCondition MLLP::write(std::ostream& io, const somi::hl7::Message& msg, const somi::hl7::MessageConfig& config) const
{
    try
    {
        io << m_SB;
        io << msg.toString(config);
        io << m_EB << m_CR;

        if (io.fail())
            return makeOFCondition(OFM_sominet,
                ENetworkCond_SendFailed,
                OF_error,
                ( std::string("Failed to write HL7 message: ") + strerror(errno)).c_str());

        if (io.bad())
            return makeOFCondition(OFM_sominet,
                ENetworkCond_SendFailed,
                OF_error,
                "Failed to write HL7 message: badbit is set");
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(
            OFM_sominet, ENetworkCond_SendFailed, OF_error, (std::string("Failed to write HL7 message: ") + e.what()).c_str());
    }

    return EC_Normal;
}

OFCondition MLLP::send(somi::net::Connection& con,
    const somi::hl7::Message& msg,
    const somi::hl7::MessageConfig& config,
    const std::function<void(std::string_view)>& fRawDataReader) const
{
    std::string out;

    out.reserve(msg.length() + 4);
    out += m_SB;
    out += msg.toString(config);
    out += m_EB;
    out += m_CR;

    if (fRawDataReader)
        fRawDataReader(out);

    auto r_ = con.write(out.data(), out.length());

    if (r_ < 0 || static_cast<size_t>(r_) != out.length())
    {
        std::string error_message = "Failed to send " + std::to_string(out.length())
            + " bytes of HL7 message block: " + con.getLastErrorCode().message();

        return makeOFCondition(OFM_sominet, ENetworkCond_SendFailed, OF_error, error_message.c_str());
    }

    return EC_Normal;
}

OFCondition MLLP::recv(somi::net::Connection& con,
    std::unique_ptr<somi::hl7::Message>& rsp,
    const std::function<void(bool, std::string_view)>& fRawDataReader) const
{
    OFCondition cond;
    Context ctx;

    do
    {
        cond = recv(ctx);
        if (cond.bad())
            return cond;

        switch (ctx.status)
        {
            case Context::Status::invalid_data:
                if (ctx.size > 0)
                {
                    std::string invalid_data(ctx.rqueue.pop_front(ctx.size));
                    if (fRawDataReader)
                        fRawDataReader(false, invalid_data);
                }
                return EC_SOMI_HL7_InvalidMLLP;
            case Context::Status::invalid_message:
                if (ctx.size > 0)
                {
                    std::string invalid_message(ctx.rqueue.pop_front(ctx.size));
                    if (fRawDataReader)
                        fRawDataReader(false, invalid_message);
                }
                return EC_SOMI_HL7_InvalidMessage;
            case Context::Status::data_processed:
                break;
            case Context::Status::want_more_data:
            {
                std::string rbuf(4096, '\0');
                ssize_t bytes = con.read(rbuf.data(), rbuf.size());
                if (bytes <= 0)
                {
                    if (bytes == 0 && ctx.size == 0)
                        return EC_SOMI_NET_ConnectionClosed;

                    std::string error_message = "Failed to receive HL7 message block: " + con.getLastErrorCode().message();
                    return makeOFCondition(OFM_sominet, ENetworkCond_RecvFailed, OF_error, error_message.c_str());
                }
                rbuf.resize(static_cast<size_t>(bytes));
                ctx.rqueue.push_back(std::move(rbuf));
            }
            break;
            case Context::Status::message_ready:
                rsp = std::move(ctx.message);
                if (fRawDataReader)
                {
                    std::string message_raw_data(ctx.rqueue.pop_front(ctx.size));
                    fRawDataReader(true, message_raw_data);
                }
                return EC_Normal;
        }
    } while (1);

    return EC_Normal;
}

OFCondition MLLP::recv(Context& ctx) const
{
    if (ctx.size >= ctx.rqueue.size())
    {
        // no new data in queue
        ctx.status = Context::Status::want_more_data;
        return EC_Normal;
    }

    switch (ctx.step)
    {
        case FSM::find_start_block:
        {
            // find HL7 start block symbol
            ssize_t pos = ctx.rqueue.find(std::string_view(&m_SB, 1), ctx.size);
            if (pos >= 0)
            {
                if (pos != 0)
                {
                    // SB is not at the beginning, so, we have to notify caller
                    ctx.status = Context::Status::invalid_data;
                    ctx.size = static_cast<size_t>(pos);
                }
                else
                {
                    // okay, we are ready to collect a message body and find <EB>
                    ctx.step = FSM::find_end_block;
                    ctx.status = Context::Status::data_processed;
                    ctx.size = 1;
                }
            }
            else
            {
                // no SB, skip everything and/or require more data
                ctx.size = ctx.rqueue.size();
                ctx.status = ctx.size ? Context::Status::invalid_data : Context::Status::want_more_data;
            }
        }
        break;
        case FSM::find_end_block:
        {
            // find HL7 end block symbol
            ssize_t pos = ctx.rqueue.find(std::string_view(&m_EB, 1), ctx.size);
            if (pos < 0)
            {
                // no EB in current packet
                // ask for more data
                // FSM is stay in find_end_block
                ctx.status = Context::Status::want_more_data;
                ctx.size = ctx.rqueue.size();
            }
            else
            {
                // EB is detected
                ctx.step = FSM::skip_end_block_suffix;
                ctx.status = Context::Status::data_processed;
                ctx.size = static_cast<size_t>(pos) + 1;
            }
        }
        break;
        case FSM::skip_end_block_suffix:
        {
            char cr;
            if (ctx.rqueue.read_front(&cr, 1, ctx.size) == 0)
                return EC_MemoryExhausted;

            if (cr == m_CR)
            {
                // return machine to start position
                ctx.step = FSM::find_start_block;
                // eat <CR>
                ctx.size++;
                auto message = std::make_unique<somi::hl7::Message>();
                ctx.status = message->set(ctx.rqueue.read_front(ctx.size - 3, 1)) ? Context::Status::message_ready
                                                                                  : Context::Status::invalid_message;
                ctx.message = std::move(message);
            }
            else
            {
                // return machine to start position
                ctx.step = FSM::find_start_block;
                auto message = std::make_unique<somi::hl7::Message>();
                ctx.status = message->set(ctx.rqueue.read_front(ctx.size - 2, 1)) ? Context::Status::message_ready
                                                                                  : Context::Status::invalid_message;
                ctx.message = std::move(message);
            }
        }
        break;
    }
    return EC_Normal;
}

}
}
}
