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
#include <somi/utils/sysutils.h>
#include <string>

NSTEST(ttyname)
{
    // пока в виде диагностического сообщения
    std::string name;
    if (somi::sysutil::ttyname(name))
    {
        NSDIAG("somi::sysutil::ttyname = " + name);
    }
    return 0;
}

NSTEST(username)
{
    // пока в виде диагностического сообщения
    std::string name;
    if (somi::sysutil::username(name))
    {
        NSDIAG("somi::sysutil::username = " + name);
    }

    return 0;
}
