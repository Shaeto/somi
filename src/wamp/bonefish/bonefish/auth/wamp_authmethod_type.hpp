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
