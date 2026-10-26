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

#ifndef BONEFISH_MESSAGES_WAMP_WELCOME_DETAILS_HPP
#define BONEFISH_MESSAGES_WAMP_WELCOME_DETAILS_HPP

#include <bonefish/roles/wamp_role.hpp>
#include <bonefish/roles/wamp_role_type.hpp>

#include <cstddef>
#include <msgpack.hpp>
#include <unordered_set>

namespace bonefish
{

class wamp_welcome_details
{
public:
    wamp_welcome_details();
    wamp_welcome_details(const wamp_welcome_details& that);
    virtual ~wamp_welcome_details();

    msgpack::object marshal(msgpack::zone& zone) const;
    void unmarshal(const msgpack::object& details);

    const std::unordered_set<wamp_role>& get_roles() const;
    const wamp_role* get_role(wamp_role_type role_type) const;
    void add_role(wamp_role&& role);

    template<typename T>
    T get_extra(const std::string& name) const;

    template<typename T>
    T get_extra_or(const std::string& name, const T& default_value) const;

    template<typename T>
    void set_extra(const std::string& name, const T& value);

private:
    msgpack::zone m_zone;
    std::unordered_set<wamp_role> m_roles;
    std::map<std::string, msgpack::object> m_extra;
};

inline wamp_welcome_details::wamp_welcome_details() : m_zone(), m_roles(), m_extra()
{
}

inline wamp_welcome_details::wamp_welcome_details(const wamp_welcome_details& that) : m_zone(), m_roles(that.m_roles)
{
    for (const auto& [extra_key, extra_val] : m_extra)
    {
        m_extra.insert({ extra_key, msgpack::object(extra_val, m_zone) });
    }
}

inline wamp_welcome_details::~wamp_welcome_details()
{
}

inline const std::unordered_set<wamp_role>& wamp_welcome_details::get_roles() const
{
    return m_roles;
}

inline const wamp_role* wamp_welcome_details::get_role(wamp_role_type role_type) const
{
    const auto it = std::find_if(m_roles.begin(),
        m_roles.end(),
        [&role_type](const auto& role)
        {
            return role.get_type() == role_type;
        });

    return it == m_roles.end() ? nullptr : &(*it);
}

inline void wamp_welcome_details::add_role(wamp_role&& role)
{
    m_roles.insert(std::move(role));
}

template<typename T>
T wamp_welcome_details::get_extra(const std::string& name) const
{
    const auto detail_itr = m_extra.find(name);
    if (detail_itr == m_extra.end())
    {
        throw std::invalid_argument("invalid detail requested: " + name);
    }

    return detail_itr->second.as<T>();
}

template<typename T>
T wamp_welcome_details::get_extra_or(const std::string& name, const T& default_value) const
{
    const auto detail_itr = m_extra.find(name);
    if (detail_itr == m_extra.end())
    {
        return default_value;
    }

    return detail_itr->second.as<T>();
}

template<typename T>
void wamp_welcome_details::set_extra(const std::string& name, const T& value)
{
    m_extra[name] = msgpack::object(value, m_zone);
}

}  // namespace bonefish

#endif  // BONEFISH_MESSAGES_WAMP_WELCOME_DETAILS_HPP
