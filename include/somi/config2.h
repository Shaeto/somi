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
