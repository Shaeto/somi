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