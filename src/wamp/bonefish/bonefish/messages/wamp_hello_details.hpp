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

#ifndef BONEFISH_MESSAGES_WAMP_HELLO_DETAILS_HPP
#define BONEFISH_MESSAGES_WAMP_HELLO_DETAILS_HPP

#include <bonefish/roles/wamp_role.hpp>
#include <bonefish/roles/wamp_role_type.hpp>
#include <bonefish/auth/wamp_authmethod_type.hpp>

#include <msgpack.hpp>
#include <unordered_set>

namespace bonefish {

class wamp_hello_details
{
public:
    wamp_hello_details();
    virtual ~wamp_hello_details();

    msgpack::object marshal(msgpack::zone& zone) const;
    void unmarshal(const msgpack::object& object);

    const std::unordered_set<wamp_role>& get_roles() const;
    const wamp_role* get_role(wamp_role_type role_type) const;
    void add_role(wamp_role&& role);

    const std::unordered_set<wamp_authmethod_type>& get_authmethods() const;

    const std::string& get_authid() const;
private:
    std::unordered_set<wamp_role> m_roles;
    std::unordered_set<wamp_authmethod_type> m_authmethods;
    std::string m_authid;
};

inline wamp_hello_details::wamp_hello_details()
    : m_roles(), m_authmethods(), m_authid()
{
}

inline wamp_hello_details::~wamp_hello_details()
{
}

inline const std::unordered_set<wamp_role>& wamp_hello_details::get_roles() const
{
    return m_roles;
}

inline const wamp_role* wamp_hello_details::get_role(wamp_role_type role_type) const
{
    const auto it = std::find_if(m_roles.begin(), m_roles.end(), [&role_type](const auto& role) {
        return role.get_type() == role_type;
    });

    return it == m_roles.end() ? nullptr : &(*it);
}

inline void wamp_hello_details::add_role(wamp_role&& role)
{
    m_roles.insert(std::move(role));
}

inline const std::unordered_set<wamp_authmethod_type>& wamp_hello_details::get_authmethods() const
{
    return m_authmethods;
}

inline const std::string& wamp_hello_details::get_authid() const
{
    return m_authid;
}

} // namespace bonefish

#endif // BONEFISH_MESSAGES_WAMP_HELLO_DETAILS_HPP
