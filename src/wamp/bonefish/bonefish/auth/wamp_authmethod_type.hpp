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

#ifndef BONEFISH_AUTH_WAMP_AUTHMETHOD_TYPE_HPP
#define BONEFISH_AUTH_WAMP_AUTHMETHOD_TYPE_HPP

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <type_traits>

namespace bonefish
{

enum class wamp_authmethod_type : uint16_t
{
    ANONYMOUS,
    WAMPCRA,
    WAMPSCRAM,
    TICKET,
    CRYPTOSIGN
};

inline constexpr std::string_view authmethod_type_to_string(const wamp_authmethod_type& type)
{
    switch (type)
    {
        case wamp_authmethod_type::ANONYMOUS:
            return "anonymous";
        case wamp_authmethod_type::WAMPCRA:
            return "wampcra";
        case wamp_authmethod_type::WAMPSCRAM:
            return "wamp-scram";
        case wamp_authmethod_type::TICKET:
            return "ticket";
        case wamp_authmethod_type::CRYPTOSIGN:
            return "cryptosign";
        default:
            break;
    }

    throw std::invalid_argument("unknown authmethod type");
}

inline constexpr wamp_authmethod_type authmethod_type_from_string(std::string_view type)
{
    if (type == "anonymous")
    {
        return wamp_authmethod_type::ANONYMOUS;
    }

    if (type == "wampcra")
    {
        return wamp_authmethod_type::WAMPCRA;
    }

    if (type == "wamp-scram")
    {
        return wamp_authmethod_type::WAMPSCRAM;
    }

    if (type == "ticket")
    {
        return wamp_authmethod_type::TICKET;
    }

    if (type == "cryptosign")
    {
        return wamp_authmethod_type::CRYPTOSIGN;
    }

    throw std::invalid_argument("unknown authmethod type");
}

}  // namespace bonefish

namespace std
{

template<>
struct hash<bonefish::wamp_authmethod_type>
{
    size_t operator()(const bonefish::wamp_authmethod_type& type) const
    {
        return hash<std::underlying_type<bonefish::wamp_authmethod_type>::type>()(
            static_cast<std::underlying_type<bonefish::wamp_authmethod_type>::type>(type));
    }
};

}  // namespace std

#endif  // BONEFISH_AUTH_WAMP_AUTHMETHOD_TYPE_HPP
