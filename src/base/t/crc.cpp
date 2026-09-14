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
#include <somi/crypto/crchash.h>
#include <string>

// тестирование функций вычисления контрольной суммы
NSTEST(CRCSUM)
{
    std::string s = "Hello World!";

    NSCHECK(CRC64Hash::Evaluate(s.data(), s.length()) == 0x7db9cf17f71cd9acULL);
    NSCHECK(CRC32Hash::Evaluate(s.data(), s.length()) == 0x1C291CA3);
    NSCHECK(CRC16Hash::Evaluate(s.data(), s.length()) == 0x57BE);
    NSCHECK(CRC08Hash::Evaluate(s.data(), s.length()) == 253);

    return 0;
}
