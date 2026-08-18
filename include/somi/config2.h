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

#ifndef NSSOMI_CONFIG2_H
#define NSSOMI_CONFIG2_H

#include <string_view>

namespace somi
{

class config
{
public:
    static constexpr std::string_view webapi_uds_file{ "webapi.sock" };
    static constexpr std::string_view wamp_raw_uds_file{ "wampraw.sock" };
    static constexpr std::string_view wamp_ws_uds_file{ "wampws.sock" };

    static constexpr unsigned int supervisor_tokens_valid_time{24 * 60 * 60};
    static constexpr unsigned int supervisor_tokens_life_time{48 * 60 * 60};
};

}  // namespace somi

#endif  // NSSOMI_CONFIG2_H
