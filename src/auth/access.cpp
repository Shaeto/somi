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

#include <somi/auth/access.h>
#include <somi/utils/strutil.h>
#include <numeric>

#include "json/value.h"

namespace somi
{
namespace access
{

using namespace std::literals;

constexpr Permission to_permission(std::string_view s)
{
    if (s == "read"sv)
        return Permission::Read;

    if (s == "write"sv)
        return Permission::Write;

    if (s == "none"sv)
        return Permission::None;

    return Permission::Empty;
}

constexpr std::string_view to_string(Permission p)
{
    switch (p)
    {
        case Permission::None:
            return "none"sv;
        case Permission::Read:
            return "read"sv;
        case Permission::Write:
            return "write"sv;
        case Permission::Empty:
            break;
    }
    return ""sv;
}

Scope::Scope(std::string_view s, std::string_view path_delim, std::string_view perm_delim)
: m_path(somi::strutil::split(s, path_delim))
{
    m_permission = Permission::Empty;

    // extract permission from last path element if available
    if (m_path.size())
    {
        auto lea = somi::strutil::split(m_path.back(), perm_delim);

        if (lea.size() == 2)
        {
            // fix last element of path
            m_path.back() = lea.front();
            // save permission
            m_permission = to_permission(lea.back());
        }
    }
}

Scope::operator std::string() const
{
    std::string str;
    size_t l = std::accumulate(m_path.cbegin(),
        m_path.cend(),
        0U,
        [](size_t a, const auto& b)
        {
            return a + b.length();
        });

    str.reserve(l + 128);

    for (const auto& s : m_path)
    {
        if (str.length())
            str += ":"sv;
        str += s;
    }
    if (m_permission != Permission::Empty)
        str += "." + std::string{ to_string(m_permission) };

    return str;
}

Scope::operator Json::Value() const
{
    return operator std::string();
}

bool Scope::has(const Scope& scope) const
{
    auto i = m_path.begin(), j = scope.path().begin();

    if (m_path.size() < scope.path().size())
        return false;

    while (i != m_path.end() && j != scope.path().end())
    {
        if (*i != *j)
            break;

        i++;
        j++;
    }

    if (j == scope.path().end())
        return true;

    return false;
}

bool Scope::contains(const Scope& scope) const
{
    auto i = m_path.begin(), j = scope.path().begin();

    if (i != m_path.end() && *i == somi::access::SCOPE_ANY)
        // scope этого типа содержит в себе все остальные включая пустое
        return true;

    if (m_path.size() > scope.path().size())
        return false;

    while (i != m_path.end() && j != scope.path().end())
    {
        if (*i != *j)
            break;

        i++;
        j++;
    }

    if (i == m_path.end())
        return true;

    return false;
}

bool Scope::allowsAny() const
{
    return m_path.size() == 1 && m_path.front() == somi::access::SCOPE_ANY;
}

bool Scope::allows(Permission permission, const Scope& scope) const
{
    if (allowsAny())
        return true;

    switch (permission)
    {
        case Permission::Empty:
            return false;
        case Permission::None:
            // think caller what to know if user has explicit NONE
            if (scope.permission() != Permission::None)
                return false;
            break;
        case Permission::Read:
            if (scope.permission() != Permission::Read && scope.permission() != Permission::Write)
                return false;
            break;
        case Permission::Write:
            if (scope.permission() != Permission::Write)
                return false;
            break;
    }

    return contains(scope);
}

bool Scope::allowed(const Scope& scope, Permission permission) const
{
    if (scope.allowsAny())
        return true;

    switch (permission)
    {
        case Permission::Empty:
            return false;
        case Permission::None:
            // think caller what to know if user has explicit NONE
            if (this->permission() != Permission::None)
                return false;
            break;
        case Permission::Read:
            if (this->permission() != Permission::Read && this->permission() != Permission::Write)
                return false;
            break;
        case Permission::Write:
            if (this->permission() != Permission::Write)
                return false;
            break;
    }

    return contains(scope);
}

Scopes::Scopes(std::string_view s)
{
    if (s.length())
    {
        auto scopes = somi::strutil::split(s, " "sv);

        for (const auto& scope : scopes)
        {
            assign(somi::access::Scope(scope));
        }
    }
}

Scopes::Scopes(const std::string& s) : Scopes(std::string_view{ s })
{
}

void Scopes::assign(const std::vector<Scope>& scopes)
{
    for (const auto& s : scopes)
    {
        assign(s);
    }
}

bool Scopes::allowsAny() const
{
    return std::any_of(m_scopes.cbegin(),
        m_scopes.cend(),
        [](const auto& scope)
        {
            return scope.allowsAny();
        });
}

/*
    see Scope::has, "somi:dicom:acl".hasScope("somi:dicom") == true
*/
bool Scopes::hasScope(const Scope& resource_scope) const
{
    return std::any_of(m_scopes.cbegin(),
        m_scopes.cend(),
        [&resource_scope](const auto& scope)
        {
            return scope.has(resource_scope);
        });
}

/*
    SOMI implements hierarchical scopes
    for example, if user has assigned scope "somi:dicom"
    this method will return true on containsScope("somi:dicom:acl")
    see Scope::contains
*/
bool Scopes::containsScope(const Scope& resource_scope) const
{
    return std::any_of(m_scopes.cbegin(),
        m_scopes.cend(),
        [&resource_scope](const auto& scope)
        {
            return scope.contains(resource_scope);
        });
}

// this method ignores permission stored in scope
bool Scopes::hasAccess(const Scope& resource_scope, Permission permission) const
{
    if (m_scopes.size() == 0)
    {
        // mb resource allows any scope
        return Scope().allowed(resource_scope, permission);
    }

    return std::any_of(m_scopes.cbegin(),
        m_scopes.cend(),
        [&resource_scope, &permission](const auto& scope)
        {
            return scope.allowed(resource_scope, permission);
        });
}

std::string to_string(const std::vector<somi::access::Scope>& scopes)
{
    std::string str;

    for (const auto& scope : scopes)
    {
        if (str.length())
            str += " ";

        str += std::string{ scope };
    }

    return str;
}

Scopes::operator std::string() const
{
    return to_string(m_scopes);
}

Scopes::operator Json::Value() const
{
    return operator std::string();
}

}
}