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
#include <somi/lru.h>
#include <functional>
#include <string>

// тестирование LRU кэшей

NSTEST(LRUNoLock)
{
    {
        somi::LRUCache<std::string, char, false> cache(3);

        NSCHECK(cache.size() == 0);

        bool cond = false;

        cache.set("A", 'A');
        NSCHECK(cache.get("A",
            [&cond](const auto& value)
            {
                cond = value == 'A';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 1);

        cache.set("B", 'B');
        NSCHECK(cache.get("B",
            [&cond](const auto& value)
            {
                cond = value == 'B';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 2);

        cache.set("C", 'C');
        NSCHECK(cache.get("C",
            [&cond](const auto& value)
            {
                cond = value == 'C';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 3);

        cache.set("C", 'Z');
        NSCHECK(cache.get("C",
            [&cond](const auto& value)
            {
                cond = value == 'Z';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 3);

        cache.set("D", 'D');
        NSCHECK(cache.get("D",
            [&cond](const auto& value)
            {
                cond = value == 'D';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 3);

        NSCHECK(!cache.get("A", nullptr));
        NSCHECK(cache.get("B", nullptr));
        NSCHECK(cache.get("C", nullptr));
        NSCHECK(cache.get("D", nullptr));

        NSCHECK(!cache.get("", nullptr));
        NSCHECK(!cache.get("Z", nullptr));

        cache.erase("B");
        NSCHECK(!cache.get("B", nullptr));

        NSCHECK(cache.size() != 0);
        cache.clear();
        NSCHECK(cache.size() == 0);
    }

    return 0;
}

NSTEST(LRU)
{
    {
        somi::LRUCache<std::string, char, true> cache(3);

        NSCHECK(cache.size() == 0);

        bool cond = false;

        cache.set("A", 'A');
        NSCHECK(cache.get("A",
            [&cond](const auto& value)
            {
                cond = value == 'A';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 1);

        cache.set("B", 'B');
        NSCHECK(cache.get("B",
            [&cond](const auto& value)
            {
                cond = value == 'B';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 2);

        cache.set("C", 'C');
        NSCHECK(cache.get("C",
            [&cond](const auto& value)
            {
                cond = value == 'C';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 3);

        cache.set("C", 'Z');
        NSCHECK(cache.get("C",
            [&cond](const auto& value)
            {
                cond = value == 'Z';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 3);

        cache.set("D", 'D');
        NSCHECK(cache.get("D",
            [&cond](const auto& value)
            {
                cond = value == 'D';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 3);

        NSCHECK(!cache.get("A", nullptr));
        NSCHECK(cache.get("B", nullptr));
        NSCHECK(cache.get("C", nullptr));
        NSCHECK(cache.get("D", nullptr));

        NSCHECK(!cache.get("", nullptr));
        NSCHECK(!cache.get("Z", nullptr));

        cache.erase("B");
        NSCHECK(!cache.get("B", nullptr));

        NSCHECK(cache.size() != 0);
        cache.clear();
        NSCHECK(cache.size() == 0);
    }

    {
        somi::LRUCache<std::string, char, true> cache(3);

        NSCHECK(cache.size() == 0);

        bool cond = false;

        NSCHECK(cache.set_if("A",
            'A',
            []([[maybe_unused]] const auto& key, [[maybe_unused]] const auto& value, [[maybe_unused]] const auto* prev_value)
                -> bool
            {
                return true;
            }));
        NSCHECK(cache.get("A",
            [&cond](const auto& value)
            {
                cond = value == 'A';
            }));
        NSCHECK(cond);
        NSCHECK(cache.size() == 1);
        NSCHECK(cache.exists("A"));

        NSCHECK(!cache.set_if("B",
            'B',
            []([[maybe_unused]] const auto& key, [[maybe_unused]] const auto& value, [[maybe_unused]] const auto* prev_value)
                -> bool
            {
                return false;
            }));
        NSCHECK(!cache.exists("B"));
        NSCHECK(cache.size() == 1);
        NSCHECK(cache.exists("A"));

        NSCHECK(!cache.clear_if(
            []() -> bool
            {
                return false;
            }));
        NSCHECK(cache.size() == 1);
        NSCHECK(cache.exists("A"));

        NSCHECK(cache.clear_if(
            []() -> bool
            {
                return true;
            }));
        NSCHECK(cache.size() == 0);
    }

    return 0;
}
