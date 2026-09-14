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

#ifndef NSSOMI_LUA_MODULE_HL7_H
#define NSSOMI_LUA_MODULE_HL7_H

#include <somi/hl7/message.h>
#include <somi/net/session.h>
#include <somi/scripting/lua.h>
#include <somi/scripting/module.h>
#include <stdint.h>
#include <string>

#include "lua.h"

namespace somi
{

namespace lua
{

class HL7Container
{
public:
    HL7Container(somi::hl7::Message* msg, bool free_msg)
    {
        m_cmessage = nullptr;
        m_message = msg;
        m_free_msg = free_msg;
    }

    HL7Container(const somi::hl7::Message* msg, bool free_msg)
    {
        m_cmessage = msg;
        m_message = nullptr;
        m_free_msg = free_msg;
    }

    HL7Container(const HL7Container&) = delete;

    HL7Container(HL7Container&&) = delete;

    HL7Container& operator=(const HL7Container&) = delete;

    virtual ~HL7Container()
    {
        if (m_free_msg)
        {
            if (m_message)
            {
                delete m_message;
            }
            else if (m_cmessage)
            {
                delete m_cmessage;
            }
        }
    }

    somi::hl7::Message* message() const
    {
        return m_message;
    }

    const somi::hl7::Message* cmessage() const
    {
        return m_message ? m_message : m_cmessage;
    }

    void setNetworkParams(const somi::net::DicomSession& session)
    {
        m_session = session;
    }

    std::string getSourceHost() const
    {
        return m_session.callingHost();
    }

    std::string getLocalAddr() const
    {
        return m_session.calledHost();
    }

    int getLocalPort() const
    {
        return m_session.calledPort();
    }

    uint64_t cid() const
    {
        return m_session.cid();
    }

protected:
private:
    const somi::hl7::Message* m_cmessage;
    somi::hl7::Message* m_message;
    bool m_free_msg;
    somi::net::DicomSession m_session;
};

class ModuleHL7 : public Module
{
public:
    ModuleHL7();

    std::vector<std::string> names() const override;

    static bool is_hl7_object(lua_State* state, int index);
    static HL7Container* get_object(lua_State* state, int index);
    static void put_object(lua_State* state, HL7Container* p);

public:
    static const char* CLASS_TYPE;
};

}
}
#endif
