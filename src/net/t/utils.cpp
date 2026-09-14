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
#include <somi/net/utils.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/net/address.h>
#include <string>

class OFLogger;

extern OFLogger testLogger;

NSTEST(UTILS)
{
    // тестирование класса somi::net::Utils

    {
        somi::net::Address a("tcp://127.0.0.1");
        somi::net::Address b;

        NSCHECK(somi::net::Utils::resolveIPToHostName(a, b).good());
        NSCHECK(b.host().toString() == "localhost");
    }

    return 0;
}
