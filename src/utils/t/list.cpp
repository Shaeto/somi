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
#include <somi/utils/list.h>
#include <string>
#include <string_view>

NSTEST(alist)
{
    {
        somi::list l;
        NSCHECK(l.Parse("hello=world|a=0|b=100|c=3.14"));
        NSCHECK(l.Find("hello") == "world");
        NSCHECK(l.Find("a") == "0");
        NSCHECK(l.Findi("a") == 0);
        NSCHECK(l.Find("b") == "100");
        NSCHECK(l.Findi("b") == 100);
        NSCHECK(l.Findd("c") == 3.14);
    }

    {
        // copy

        somi::list a;
        NSCHECK(a.Parse("hello=world|a=0|b=100|c=3.14"));
        somi::list b(a);
        NSCHECK(b.Find("hello") == "world");
        NSCHECK(b.Find("a") == "0");
        NSCHECK(b.Findi("a") == 0);
        NSCHECK(b.Find("b") == "100");
        NSCHECK(b.Findi("b") == 100);
        NSCHECK(b.Findd("c") == 3.14);
    }

    {
        // move

        somi::list a;
        NSCHECK(a.Parse("hello=world|a=0|b=100|c=3.14"));
        somi::list b(std::move(a));
        NSCHECK(b.Find("hello") == "world");
        NSCHECK(b.Find("a") == "0");
        NSCHECK(b.Findi("a") == 0);
        NSCHECK(b.Find("b") == "100");
        NSCHECK(b.Findi("b") == 100);
        NSCHECK(b.Findd("c") == 3.14);
    }

    return 0;
}
