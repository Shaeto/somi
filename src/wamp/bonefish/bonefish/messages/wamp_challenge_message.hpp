/**
 *  Copyright (C) 2015 Topology LP
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 */

#ifndef BONEFISH_MESSAGES_WAMP_CHALLENGE_MESSAGE_HPP
#define BONEFISH_MESSAGES_WAMP_CHALLENGE_MESSAGE_HPP

#include <bonefish/identifiers/wamp_session_id.hpp>
#include <bonefish/messages/wamp_message.hpp>
#include <bonefish/messages/wamp_message_defaults.hpp>
#include <bonefish/messages/wamp_message_type.hpp>
#include <bonefish/auth/wamp_authmethod_type.hpp>

#include <cassert>
#include <cstddef>
#include <msgpack.hpp>
#include <ostream>
#include <stdexcept>
#include <vector>

namespace bonefish
{

//
// [CHALLENGE, AuthMethod|string, Extra|dict]
//
class wamp_challenge_message : public wamp_message
{
public:
    wamp_challenge_message();
    wamp_challenge_message(msgpack::zone&& zone);
    virtual ~wamp_challenge_message() override;

    virtual wamp_message_type get_type() const override;
    virtual std::vector<msgpack::object> marshal() const override;
    virtual void unmarshal(const std::vector<msgpack::object>& fields, msgpack::zone&& zone) override;

    wamp_authmethod_type get_authmethod() const;
    const msgpack::object& get_extra() const;

    void set_authmethod(const wamp_authmethod_type& authmethod_type);
    void set_extra(const msgpack::object&);

private:
    msgpack::object m_type;
    msgpack::object m_authmethod;
    msgpack::object m_extra;

private:
    static const size_t NUM_FIELDS = 3;
};

inline wamp_challenge_message::wamp_challenge_message() : wamp_challenge_message(msgpack::zone())
{
}

inline wamp_challenge_message::wamp_challenge_message(msgpack::zone&& zone)
: wamp_message(std::move(zone))
, m_type(wamp_message_type::CHALLENGE)
, m_authmethod()
, m_extra(msgpack_empty_map())
{
}

inline wamp_challenge_message::~wamp_challenge_message()
{
}

inline wamp_message_type wamp_challenge_message::get_type() const
{
    return m_type.as<wamp_message_type>();
}

inline std::vector<msgpack::object> wamp_challenge_message::marshal() const
{
    std::vector<msgpack::object> fields{ m_type, m_authmethod, m_extra };
    return fields;
}

inline void wamp_challenge_message::unmarshal(const std::vector<msgpack::object>& fields, msgpack::zone&& zone)
{
    if (fields.size() != NUM_FIELDS)
    {
        throw std::invalid_argument("invalid number of fields");
    }

    if (fields[0].as<wamp_message_type>() != get_type())
    {
        throw std::invalid_argument("invalid message type");
    }

    acquire_zone(std::move(zone));
    m_authmethod = fields[1];
    m_extra = fields[2];
}

inline wamp_authmethod_type wamp_challenge_message::get_authmethod() const
{
    return authmethod_type_from_string(m_authmethod.as<std::string>());
}

inline const msgpack::object& wamp_challenge_message::get_extra() const
{
    return m_extra;
}

inline void wamp_challenge_message::set_authmethod(const wamp_authmethod_type& authmethod_type)
{
    m_authmethod = msgpack::object(authmethod_type_to_string(authmethod_type));
}

inline void wamp_challenge_message::set_extra(const msgpack::object& extra)
{
    assert(extra.type == msgpack::type::MAP);
    m_extra = msgpack::object(extra, get_zone());
}

inline std::ostream& operator<<(std::ostream& os, const wamp_challenge_message& message)
{
    os << "challenge [" << authmethod_type_to_string(message.get_authmethod()) << ", " << message.get_extra() << "]";
    return os;
}

}  // namespace bonefish

#endif  // BONEFISH_MESSAGES_WAMP_CHALLENGE_MESSAGE_HPP
