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
