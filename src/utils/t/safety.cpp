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

#include <somi/tests/test.h>
#include <somi/utils/safety.h>

#include <dcmtk/oflog/oflog.h>

// тест блокировки по количеству событий во временном интервале
NSTEST(BRUTEFORCE)
{
    {
        somi::net::BrutForceProtection bfp(1, 100, 2);
        for (int i = 0; i < 99; ++i)
            bfp.attacked("a", "b");
        NSCHECK(bfp.blocked("a", "b") == 0);
    }

    {
        somi::net::BrutForceProtection bfp(1, 100, 2);
        for (int i = 0; i < 100; ++i)
            bfp.attacked("a", "b");
        NSCHECK(bfp.blocked("a", "b") == 2);
    }

    return 0;
}
