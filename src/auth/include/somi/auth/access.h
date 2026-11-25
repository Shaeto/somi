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

#ifndef NSSOMI_AUTH_ACCESS_H
#define NSSOMI_AUTH_ACCESS_H

#include <json/value.h>
#include <stddef.h>
#include <string>
#include <string_view>
#include <vector>
#include <list>
#include <algorithm>
#include <iterator>
#include <utility>

namespace somi
{
namespace access
{

enum class Permission
{
    Empty,  // not provided
    None,   // no access
    Read,   // only read is allowed
    Write   // both read and write are allowed
};

constexpr Permission to_permission(std::string_view s);
constexpr std::string_view to_string(Permission p);

using namespace std::literals::string_view_literals;

constexpr std::string_view SCOPE_ANY = "*"sv;
constexpr std::string_view SCOPE_OPENID = "openid"sv;
constexpr std::string_view SCOPE_PROFILE = "profile"sv;
constexpr std::string_view SCOPE_EMAIL = "email"sv;
constexpr std::string_view SCOPE_OAUTH_TOKEN = "somi:auth:token"sv;
constexpr std::string_view SCOPE_STUDY = "somi:storage:study"sv;
constexpr std::string_view SCOPE_HL7_MESSAGE = "somi:storage:hl7"sv;
constexpr std::string_view SCOPE_SCRIPTING = "somi:scripting"sv;
constexpr std::string_view SCOPE_LICENSE = "somi:license"sv;
constexpr std::string_view SCOPE_USER = "somi:identity:user"sv;
constexpr std::string_view SCOPE_DEMO = "somi:demo"sv;

constexpr std::string_view SCOPE_CHANGE_PASSWORD = "somi:app:change_password"sv;

constexpr std::string_view CLIENT_SOMI = "somi"sv;

class Scope
{
public:
    Scope()
    {
        m_permission = Permission::Empty;
    }

    Scope(std::string_view s, std::string_view path_delim = ":", std::string_view perm_delim = ".");

    Scope(std::vector<std::string> path) : m_path(std::move(path)), m_permission(Permission::Empty)
    {
    }

    Scope(std::vector<std::string> path, Permission permission) : m_path(std::move(path)), m_permission(std::move(permission))
    {
    }

    const std::vector<std::string>& path() const
    {
        return m_path;
    }

    Permission permission() const
    {
        return m_permission;
    }

    // вычисляет содержит ли данная область в себе проверяемую полностью
    // "somi.dicom.test".has("somi.dicom") = YES
    // "somi.dicom.test".has("somi.dicom.test.more") = NO
    bool has(const Scope& scope) const;

    // is this scope contains requested tree ?
    // "somi.dicom".contains("somi.dicom.test") = YES
    // "somi.dicom.test".contains("somi.dicom") = NO
    bool contains(const Scope& scope) const;

    // is this scope + permission allows access for requested client scope ?
    bool allows(Permission permission, const Scope& scope) const;

    // is this scope allows public access ?
    bool allowsAny() const;

    // is THAT scope + permission allows access for this scope ?
    bool allowed(const Scope& scope, Permission permission) const;

    // создает и возвращает новую область путем добавления в свой путь нового элемента
    // разрешение на область наследуется копией
    Scope append_copy(std::string pn) const
    {
        auto list = m_path;
        list.emplace_back(std::move(pn));

        return Scope(list, m_permission);
    }

    Scope& append(std::string pn)
    {
        m_path.emplace_back(std::move(pn));

        return *this;
    }

    Scope& prepend(std::string pn)
    {
        m_path.emplace(m_path.begin(), std::move(pn));
        return *this;
    }

    operator std::string() const;

    operator Json::Value() const;

private:
    std::vector<std::string> m_path;
    Permission m_permission;
};

inline std::ostream& operator<<(std::ostream& os, const Scope& scope)
{
    os << std::string{ scope };
    return os;
}

std::string to_string(const std::vector<somi::access::Scope>& scopes);

class Scopes
{
public:
    Scopes()
    {
    }

    explicit Scopes(std::string_view s);

    explicit Scopes(const std::string& s);

    Scopes(const std::list<std::string>& scopes) : m_scopes(scopes.begin(), scopes.end())
    {
    }

    Scopes(const std::vector<std::string>& scopes)
    {
        std::transform(scopes.cbegin(),
            scopes.cend(),
            std::back_inserter(m_scopes),
            [](const auto& s)
            {
                return Scope(s);
            });
    }

    Scopes(const std::vector<Scope>& scopes) : m_scopes(scopes.begin(), scopes.end())
    {
    }

    /** Returns the list of scopes
     */
    const std::vector<Scope>& list() const
    {
        return m_scopes;
    }

    /** Returns the list of scopes
     */
    std::vector<Scope>& list()
    {
        return m_scopes;
    }

    /** Returns size of the list of scopes
     */
    size_t size() const
    {
        return m_scopes.size();
    }

    /** assigns scope
     */
    void assign(Scope scope)
    {
        m_scopes.push_back(scope);
    }

    /** assigns scopes
     */
    void assign(const std::vector<Scope>& scopes);

    // is one of scopes allows public access ?
    bool allowsAny() const;

    /** is one of assigned scopes HAS scope ? (see Scope::has)
     */
    bool hasScope(const Scope& resource_scope) const;

    /** is one of assigned scopes CONTAINS scope ? (see Scope::has)
     */
    bool containsScope(const Scope& resource_scope) const;

    /** checks authorization
     */
    bool hasAccess(const Scope& resource_scope, Permission permission) const;

    operator std::string() const;

    operator Json::Value() const;

private:
    /// list of assigned scopes
    std::vector<Scope> m_scopes;
};

inline std::ostream& operator<<(std::ostream& os, const Scopes& scopes)
{
    os << "{";
    for (const auto& scope : scopes.list())
    {
        os << std::string{ scope } << ",";
    }
    os << "}";
    return os;
}

class Credential
{
public:
    // constructor
    Credential()
    : m_client_id{}
    , m_auth_uid{}
    , m_auth_id{}
    , m_auth_role{}
    , m_auth_name{}
    , m_scopes{}
    , m_access_token{}
    , m_access_token_issued_at{}
    , m_access_token_expires_in{}
    , m_refresh_token{}
    , m_refresh_token_issued_at{}
    , m_refresh_token_expires_in{}
    , m_valid{ false }
    , m_status_description{}
    {
    }

    // constructor
    Credential(
        bool valid, std::string client_id, std::string auth_uid, std::string auth_id, std::string auth_role, Scopes scopes)
    : m_client_id(std::move(client_id))
    , m_auth_uid(std::move(auth_uid))
    , m_auth_id(std::move(auth_id))
    , m_auth_role(std::move(auth_role))
    , m_auth_name()
    , m_scopes(std::move(scopes))
    , m_access_token{}
    , m_access_token_issued_at{}
    , m_access_token_expires_in{}
    , m_refresh_token{}
    , m_refresh_token_issued_at{}
    , m_refresh_token_expires_in{}
    , m_valid(valid)
    , m_status_description()
    {
    }

    /** is HAS (see Scope::has) requested scope using list of available user assigned scopes
     */
    bool hasScope(const Scope& resource_scope) const
    {
        return m_scopes.hasScope(resource_scope);
    }

    /** is CONTAINS (see Scope::contains) requested scope using list of available user assigned scopes
     */
    bool containsScope(const Scope& resource_scope) const
    {
        return m_scopes.containsScope(resource_scope);
    }

    /** checks authorization
     */
    bool hasAccess(const Scope& resource_scope, Permission permission) const
    {
        return m_scopes.hasAccess(resource_scope, permission);
    }

    /** Returns the client application identifier
     */
    const std::string& get_client_id() const
    {
        return m_client_id;
    }

    /** Sets the client application identifier
     */
    void set_client_id(std::string id)
    {
        m_client_id = std::move(id);
    }

    /** Returns the auth unique identifier
     */
    const std::string& get_auth_uid() const
    {
        return m_auth_uid;
    }

    /** Sets the auth unique identifier
     */
    void set_auth_uid(std::string uid)
    {
        m_auth_uid = std::move(uid);
    }

    /** Returns the auth identifier
     */
    const std::string& get_auth_id() const
    {
        return m_auth_id;
    }

    /** Sets the auth identifier
     */
    void set_auth_id(std::string id)
    {
        m_auth_id = std::move(id);
    }

    /** Returns the auth role
     */
    const std::string& get_auth_role() const
    {
        return m_auth_role;
    }

    /** Sets the auth role
     */
    void set_auth_role(std::string role)
    {
        m_auth_role = std::move(role);
    }

    /** Returns the auth name
     */
    const std::string& get_auth_name() const
    {
        return m_auth_name;
    }

    /** Sets the auth name
     */
    void set_auth_name(std::string name)
    {
        m_auth_name = std::move(name);
    }

    /** Returns the auth access token
     */
    const std::string& get_access_token() const
    {
        return m_access_token;
    }

    /** Returns the auth access token issue timestamp
     */
    time_t get_access_token_issued_at() const
    {
        return m_access_token_issued_at;
    }

    /** Returns the auth access token expires interval
     */
    unsigned int get_access_token_expires_in() const
    {
        return m_access_token_expires_in;
    }

    /** Sets the access token parameters
     */
    void set_access_token(std::string token, time_t token_issued_at, unsigned int token_expires_in)
    {
        m_access_token = std::move(token);
        m_access_token_issued_at = token_issued_at;
        m_access_token_expires_in = token_expires_in;
    }

    /** Returns the auth refresh token
     */
    const std::string& get_refresh_token() const
    {
        return m_refresh_token;
    }

    /** Returns the auth refresh token issue timestamp
     */
    time_t get_refresh_token_issued_at() const
    {
        return m_refresh_token_issued_at;
    }

    /** Returns the auth refresh token expires interval
     */
    unsigned int get_refresh_token_expires_in() const
    {
        return m_refresh_token_expires_in;
    }

    /** Sets the refresh token parameters
     */
    void set_refresh_token(std::string token, time_t token_issued_at, unsigned int token_expires_in)
    {
        m_refresh_token = std::move(token);
        m_refresh_token_issued_at = token_issued_at;
        m_refresh_token_expires_in = token_expires_in;
    }

    /** Returns the auth scopes
     */
    const Scopes& scopes() const
    {
        return m_scopes;
    }

    void assignScope(Scope scope)
    {
        m_scopes.assign(scope);
    }

    void assignScopes(const Scopes& scopes)
    {
        m_scopes = scopes;
    }

    void assignScopes(Scopes&& scopes)
    {
        m_scopes = std::move(scopes);
    }

    /** are client credentials valid ?
     */
    bool valid() const
    {
        return m_valid;
    }

    void valid(bool v, std::string_view description = ""sv)
    {
        m_valid = v;
        m_status_description = description;
    }

    const std::string& status_description() const
    {
        return m_status_description;
    }

protected:
private:
    /// client id
    std::string m_client_id;

    /// auth uid
    std::string m_auth_uid;

    /// auth id
    std::string m_auth_id;

    /// auth role
    std::string m_auth_role;

    /// auth name
    std::string m_auth_name;

    /// Scopes
    Scopes m_scopes;

    /// access token
    std::string m_access_token;
    time_t m_access_token_issued_at;
    unsigned int m_access_token_expires_in;

    /// refresh token
    std::string m_refresh_token;
    time_t m_refresh_token_issued_at;
    unsigned int m_refresh_token_expires_in;

    /// is credentials valid ?
    bool m_valid;

    /// textual description of the credentials status (why it valid or invalid)
    std::string m_status_description;
};

}
}
#endif  // NSSOMI_AUTH_ACCESS_H