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
