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

#ifndef NSSOMI_AUTH_SCHEME_SCOPES_H
#define NSSOMI_AUTH_SCHEME_SCOPES_H

#include <somi/auth/access.h>
#include <utility>
#include <array>

namespace somi
{
namespace access
{

namespace scope
{
inline constexpr std::string_view all = "somi";
}  // namespace scope


const Scope& topic_to_scope(std::string_view topic);

}  // namespace access
}  // namespace somi

#endif  // NSSOMI_AUTH_SCHEME_SCOPES_H

// подключаем автоматически сгенерированный файл
#include <somi/auth/schemes.h>
