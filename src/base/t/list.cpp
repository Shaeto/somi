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
#include <somi/uniqlist.h>
#include <functional>
#include <string>
#include <utility>

// тестирование списковых классов

NSTEST(UniqList1)
{
    {
        somi::UniqueList<char, int> list;

        NSCHECK(list.size() == 0);

        list.push_back('A', 0);
        NSCHECK(list.size() == 1);
        NSCHECK(list.back() == 0);

        list.push_back('B', 10);
        NSCHECK(list.size() == 2);
        NSCHECK(list.back() == 10);

        bool cond = false;
        list.push_back('A',
            1,
            [&cond](const auto& key, const auto& value)
            {
                cond = (key == 'A') && (value == 0);
            });
        NSCHECK(cond);
        NSCHECK(list.size() == 2);
        NSCHECK(list.front() == 1);
        NSCHECK(list.back() == 10);

        list.push_back('B', 11);
        NSCHECK(list.size() == 2);
        NSCHECK(list.front() == 1);
        NSCHECK(list.back() == 11);

        NSCHECK(list.pop_back_value() == 11);
        NSCHECK(list.back() == 1);
        NSCHECK(list.size() == 1);

        list.clear();
        NSCHECK(list.size() == 0);
    }
    return 0;
}

NSTEST(UniqList2)
{
    {
        typedef char key_type;
        typedef int value_type;

        somi::UniqueList<key_type, value_type> list;

        NSCHECK(list.size() == 0);

        key_type key = 'A';
        value_type value = 0;
        list.push_back(key, value);
        NSCHECK(list.size() == 1);
        NSCHECK(list.back() == 0);

        key = 'B';
        value = 10;
        list.push_back(key, value);
        NSCHECK(list.size() == 2);
        NSCHECK(list.back() == 10);

        key = 'A';
        value = 1;
        list.push_back(key, value);
        NSCHECK(list.size() == 2);
        NSCHECK(list.front() == 1);
        NSCHECK(list.back() == 10);

        key = 'B';
        value = 11;
        list.push_back(key, value);
        NSCHECK(list.size() == 2);
        NSCHECK(list.front() == 1);
        NSCHECK(list.back() == 11);

        NSCHECK(list.pop_back_value() == 11);
        NSCHECK(list.back() == 1);
        NSCHECK(list.size() == 1);

        list.clear();
        NSCHECK(list.size() == 0);
    }
    return 0;
}

NSTEST(UniqList3)
{
    {
        typedef char key_type;
        typedef int value_type;

        somi::UniqueList<key_type, value_type> list;

        NSCHECK(list.size() == 0);

        key_type key = 'A';
        value_type value = 0;
        list.push_back(std::move(key), std::move(value));
        NSCHECK(list.size() == 1);
        NSCHECK(list.back() == 0);

        key = 'B';
        value = 10;
        list.push_back(std::move(key), std::move(value));
        NSCHECK(list.size() == 2);
        NSCHECK(list.back() == 10);

        key = 'A';
        value = 1;
        list.push_back(std::move(key), std::move(value));
        NSCHECK(list.size() == 2);
        NSCHECK(list.front() == 1);
        NSCHECK(list.back() == 10);

        key = 'B';
        value = 11;
        list.push_back(std::move(key), std::move(value));
        NSCHECK(list.size() == 2);
        NSCHECK(list.front() == 1);
        NSCHECK(list.back() == 11);

        NSCHECK(list.pop_back_value() == 11);
        NSCHECK(list.back() == 1);
        NSCHECK(list.size() == 1);

        list.clear();
        NSCHECK(list.size() == 0);
    }

    return 0;
}
