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
            [](const auto& key, const auto& value, const auto* prev_value) -> bool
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
            [](const auto& key, const auto& value, const auto* prev_value) -> bool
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
