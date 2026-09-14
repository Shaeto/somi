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

#ifndef NSSOMI_AUTH_URN_H
#define NSSOMI_AUTH_URN_H

#include <string_view>

namespace somi
{

namespace auth
{

namespace urn
{

using namespace std::literals::string_view_literals;

// WAMP topic
constexpr std::string_view WampTopic = "urn:somi:wamp:topic:"sv;

// WAMP procedure
constexpr std::string_view WampProcedure = "urn:somi:wamp:rpc:"sv;

}  // namespace urn
}  // namespace auth
}  // namespace somi

#endif  // NSSOMI_AUTH_URN_H