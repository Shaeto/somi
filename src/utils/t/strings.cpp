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
#include <somi/utils/strutil.h>
#include <functional>
#include <list>
#include <string>
#include <string_view>
#include <vector>

NSTEST(strings_format)
{
    {
        std::string s;
        NSCHECK(somi::strutil::format(s, 1024, "%08x: Hello, %s", 184594741, "World!") == "0b00b135: Hello, World!");
    }
    return 0;
}

NSTEST(strings_join)
{
    {
        std::string s = somi::strutil::join(",", std::vector<std::string>{ "1", "2", "3", "4", "5" });
        NSCHECK(s == "1,2,3,4,5");
    }
    {
        std::string s = somi::strutil::join(",", std::list<std::string>{ "1", "2", "3", "4", "5" });
        NSCHECK(s == "1,2,3,4,5");
    }
    {
        std::string s = somi::strutil::joinT<int>(",",
            std::vector<int>{ 1, 2, 3, 4, 5 },
            [](const auto& a)
            {
                return std::to_string(a);
            });
        NSCHECK(s == "1,2,3,4,5");
    }
    return 0;
}

NSTEST(strings_trim)
{
    {
        NSCHECK(somi::strutil::trim("ABC") == "ABC");
        NSCHECK(somi::strutil::trim("   ABC") == "ABC");
        NSCHECK(somi::strutil::trim("ABC   ") == "ABC");
        NSCHECK(somi::strutil::trim("   ABC   ") == "ABC");
    }
    {
        NSCHECK(somi::strutil::trimLeft("ABC") == "ABC");
        NSCHECK(somi::strutil::trimLeft("   ABC") == "ABC");
        NSCHECK(somi::strutil::trimLeft("ABC   ") == "ABC   ");
        NSCHECK(somi::strutil::trimLeft("   ABC   ") == "ABC   ");
    }
    {
        NSCHECK(somi::strutil::trimRight("ABC") == "ABC");
        NSCHECK(somi::strutil::trimRight("ABC   ") == "ABC");
        NSCHECK(somi::strutil::trimRight("   ABC") == "   ABC");
        NSCHECK(somi::strutil::trimRight("   ABC   ") == "   ABC");
    }
    return 0;
}

NSTEST(strings_unescape)
{
    using namespace std::string_view_literals;
    NSCHECK(somi::strutil::unescape(R"(\n\t\r\\\"\'\0\z\101)") == "\n\t\r\\\"'\0\\zA"sv);
    {
        std::string str_raw
            = somi::strutil::unescape(R"(\u041F\u0440\u0438\u0432\u0435\u0442\u002C\u0020\u041C\u0438\u0440\u0021)");
        NSCHECK(str_raw.length() && (str_raw.length() % 2) == 0);
        std::u16string u16_str(reinterpret_cast<const char16_t*>(str_raw.c_str()), str_raw.length() / 2);
        NSCHECK(u16_str == u"Привет, Мир!");
    }
    return 0;
}
