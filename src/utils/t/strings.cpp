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

NSTEST(strings_split)
{
    {
        std::vector<std::string> v = somi::strutil::split("1,2,3,4,5", ",");
        NSCHECK(v.size() == 5);
        NSCHECK(v[0] == "1" && v[1] == "2" && v[2] == "3" && v[3] == "4" && v[4] == "5");
    }

    {
        std::vector<std::string_view> v = somi::strutil::split_sv("1,2,3,4,5", ",");
        NSCHECK(v.size() == 5);
        NSCHECK(v[0] == "1" && v[1] == "2" && v[2] == "3" && v[3] == "4" && v[4] == "5");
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
        std::string s = somi::strutil::join(",", std::vector<std::string_view>{ "1", "2", "3", "4", "5" });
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
        NSCHECK(somi::strutil::trim("") == "");
        NSCHECK(somi::strutil::trim("    ") == "");
        NSCHECK(somi::strutil::trim("ABC") == "ABC");
        NSCHECK(somi::strutil::trim("   ABC") == "ABC");
        NSCHECK(somi::strutil::trim("ABC   ") == "ABC");
        NSCHECK(somi::strutil::trim("   ABC   ") == "ABC");
    }
    {
        NSCHECK(somi::strutil::trim_sv("") == "");
        NSCHECK(somi::strutil::trim_sv("    ") == "");
        NSCHECK(somi::strutil::trim_sv("ABC") == "ABC");
        NSCHECK(somi::strutil::trim_sv("   ABC") == "ABC");
        NSCHECK(somi::strutil::trim_sv("ABC   ") == "ABC");
        NSCHECK(somi::strutil::trim_sv("   ABC   ") == "ABC");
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
