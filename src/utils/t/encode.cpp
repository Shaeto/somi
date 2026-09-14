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
