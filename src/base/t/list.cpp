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
