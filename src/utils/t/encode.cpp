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
#include <somi/utils/encode.h>
#include <somi/utils/decode.h>
#include <string>
#include <string_view>
#include <vector>

NSTEST(base_encode)
{
    std::string s = "_/I_UH=r2t2H,VNrSgaXbZO`jjTIzDo:alBjIpgfq?5=ymT-X5Z6";

    NSCHECK(Base16Encode(s)
        == "5F2F495F55483D72327432482C564E7253676158625A4F606A6A54497A446F3A616C426A49706766713F353D796D542D58355A36");
    NSCHECK(
        Base16Decode("5F2F495F55483D72327432482C564E7253676158625A4F606A6A54497A446F3A616C426A49706766713F353D796D542D58355A36")
        == s);

    NSCHECK(Base32Encode(s) == "L4XUSX2VJA6XEMTUGJECYVSOOJJWOYKYMJNE6YDKNJKES6SEN45GC3CCNJEXAZ3GOE7TKPLZNVKC2WBVLI3A====");
    NSCHECK(Base32Decode("L4XUSX2VJA6XEMTUGJECYVSOOJJWOYKYMJNE6YDKNJKES6SEN45GC3CCNJEXAZ3GOE7TKPLZNVKC2WBVLI3A====") == s);

    NSCHECK(Base64Encode(s) == "Xy9JX1VIPXIydDJILFZOclNnYVhiWk9gampUSXpEbzphbEJqSXBnZnE/NT15bVQtWDVaNg==");
    NSCHECK(Base64Decode("Xy9JX1VIPXIydDJILFZOclNnYVhiWk9gampUSXpEbzphbEJqSXBnZnE/NT15bVQtWDVaNg==") == s);

    return 0;
}

NSTEST(base64u_encode)
{
    struct Base64TestCase
    {
        std::string_view input;         // Исходная строка
        std::string_view expected_u;    // Ожидаемый Base64 URL Safe (без padding)
        std::string_view expected_std;  // Для сравнения: стандартный Base64 (с padding)
    };

    using namespace std::literals::string_view_literals;

    const std::vector<Base64TestCase> b64url_test_cases = { // === ГРУППА 1: Длина кратна 3 (Остаток 0) ===
        // В этих случаях Base64 и Base64url полностью совпадают
        { "", "", "" },
        { "any", "YW55", "YW55" },
        { "abcdef", "YWJjZGVm", "YWJjZGVm" },
        { "Привет", "0J_RgNC40LLQtdGC", "0J/RgNC40LLQtdGC" },  // UTF-8 (12 байт)

        // === ГРУППА 2: Остаток 1 байт (В стандартном Base64 было бы "==" в конце) ===
        // В Base64url хвост "==" отбрасывается, строка короче на 2 символа
        { "A", "QQ", "QQ==" },
        { "abcd", "YWJjZA", "YWJjZA==" },
        { "Hello", "SGVsbG8", "SGVsbG8=" },
        { "{~}", "e359", "e359" },

        // === ГРУППА 3: Остаток 2 байта (В стандартном Base64 было бы "=" в конце) ===
        // В Base64url хвост "=" отбрасывается, строка короче на 1 символ
        { "AB", "QUI", "QUI=" },
        { "abcde", "YWJjZGU", "YWJjZGU=" },
        { "Hello!", "SGVsbG8h", "SGVsbG8h" },

        // === ГРУППА 4: Тест на спецсимволы (бинарные данные / URL-опасные знаки) ===
        // Показывает замену '+' на '-' и '/' на '_'
        // Стандартный Base64 для этих байт дает ">>++//" или подобные сочетания
        { "\xff\xff\xff\xff"sv, "_____w", "/////w==" },
        { "\x00\x00\x0c\xff\xff"sv, "AAAM__8", "AAAM//8=" },
        { "\xFB\xFF\xBF"sv, "-_-_", "+/+/" }
    };

    for (const auto& [input, expected_u, expected_std] : b64url_test_cases)
    {
        std::size_t len_s = Base64EncodeGetLength(input.length());
        std::size_t len_u = Base64UEncodeGetLength(input.length());

        NSCHECK(len_s == expected_std.length());
        NSCHECK(len_u == expected_u.length());
        auto real_u = Base64UEncode(input);
        NSCHECK(real_u == expected_u);
        auto real_std = Base64Encode(input);
        NSCHECK(real_std == expected_std);
    }

    return 0;
}
