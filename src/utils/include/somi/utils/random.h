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

#ifndef NSSOMI_RANDOM_H
#define NSSOMI_RANDOM_H

#include <chrono>
#include <cstdlib>
#include <random>

namespace somi
{

void init_legacy_rand() noexcept
{
    unsigned int seed = 0;
    try
    {
        std::random_device rd;
        seed = rd();
    }
    catch (...)
    {
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        seed = static_cast<unsigned int>(now);
    }
    std::srand(seed);
}

}  // namespace somi

#endif  // NSSOMI_RANDOM_H