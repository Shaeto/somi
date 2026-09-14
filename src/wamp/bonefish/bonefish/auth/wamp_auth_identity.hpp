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

#ifndef BONEFISH_WAMP_AUTH_IDENTITY_HPP
#define BONEFISH_WAMP_AUTH_IDENTITY_HPP

#include <somi/auth/access.h>
#include <bonefish/auth/wamp_authmethod_type.hpp>
#include <string>
#include <string_view>

namespace bonefish
{

class wamp_auth_identity
{
public:
    wamp_auth_identity(
        std::string authid, std::string authrole, const wamp_authmethod_type& authmethod, std::string authprovider);

    ~wamp_auth_identity();

    wamp_auth_identity(wamp_auth_identity const&) = delete;
    wamp_auth_identity& operator=(wamp_auth_identity const&) = delete;

    void set_client_id(std::string client_id);
    const std::string& get_client_id() const;

    void set_authid(std::string authid);
    const std::string& get_authid() const;

    const wamp_authmethod_type& get_authmethod() const;
    const std::string& get_authprovider() const;

    void set_authtoken(std::string authtoken);
    const std::string& get_authtoken() const;

    void set_authrole(std::string authrole);
    const std::string& get_authrole() const;

    void set_auth_message(std::string auth_message);
    const std::string& get_auth_message() const;

    void set_scopes(const somi::access::Scopes& scopes);
    const somi::access::Scopes& get_scopes() const;

private:
    std::string m_client_id;
    std::string m_authid;
    std::string m_authrole;
    std::string m_authtoken;
    wamp_authmethod_type m_authmethod;
    std::string m_authprovider;
    somi::access::Scopes m_scopes;

    std::string m_auth_message;
};

inline wamp_auth_identity::wamp_auth_identity(
    std::string authid, std::string authrole, const wamp_authmethod_type& authmethod, std::string authprovider)
: m_client_id{}
, m_authid(std::move(authid))
, m_authrole(std::move(authrole))
, m_authtoken()
, m_authmethod(authmethod)
, m_authprovider(std::move(authprovider))
, m_scopes()
, m_auth_message()
{
}

inline wamp_auth_identity::~wamp_auth_identity()
{
}

inline void wamp_auth_identity::set_client_id(std::string client_id)
{
    m_client_id = std::move(client_id);
}

inline const std::string& wamp_auth_identity::get_client_id() const
{
    return m_client_id;
}

inline void wamp_auth_identity::set_authid(std::string authid)
{
    m_authid = std::move(authid);
}

inline const std::string& wamp_auth_identity::get_authid() const
{
    return m_authid;
}

inline void wamp_auth_identity::set_authrole(std::string authrole)
{
    m_authrole = std::move(authrole);
}

inline const std::string& wamp_auth_identity::get_authrole() const
{
    return m_authrole;
}

inline void wamp_auth_identity::set_authtoken(std::string authtoken)
{
    m_authtoken = std::move(authtoken);
}

inline const std::string& wamp_auth_identity::get_authtoken() const
{
    return m_authtoken;
}

inline const wamp_authmethod_type& wamp_auth_identity::get_authmethod() const
{
    return m_authmethod;
}

inline const std::string& wamp_auth_identity::get_authprovider() const
{
    return m_authprovider;
}

inline void wamp_auth_identity::set_auth_message(std::string auth_message)
{
    m_auth_message = std::move(auth_message);
}

inline const std::string& wamp_auth_identity::get_auth_message() const
{
    return m_auth_message;
}

inline void wamp_auth_identity::set_scopes(const somi::access::Scopes& scopes)
{
    m_scopes = scopes;
}

inline const somi::access::Scopes& wamp_auth_identity::get_scopes() const
{
    return m_scopes;
}

inline std::ostream& operator<<(std::ostream& os, const wamp_auth_identity& identity)
{
    os << "identity [" << identity.get_authid() << "," << identity.get_authrole() << "," << identity.get_scopes() << "]";
    return os;
}

}  // namespace bonefish

#endif  // BONEFISH_WAMP_AUTH_IDENTITY_HPP
