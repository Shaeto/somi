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
    return 0;
}
