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
