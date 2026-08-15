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
#include <somi/crypto/digest.h>
#include <sstream>
#include <string>

NSTEST(DIGEST)
{
    NSCHECK(somi::crypto::DigestSHA1("Hello World!").digest() == "2ef7bde608ce5404e97d5f042f95f89f1c232871");

    NSCHECK(somi::crypto::DigestSHA256("Hello World!").digest()
        == "7f83b1657ff1fc53b92dc18148a1d65dfc2d4b1fa3d677284addd200126d9069");

    {
        std::istringstream ss("Hello World!");
        NSCHECK(somi::crypto::DigestSHA1(ss).digest() == "2ef7bde608ce5404e97d5f042f95f89f1c232871");
    }

    {
        std::istringstream ss("Hello World!");
        NSCHECK(somi::crypto::DigestSHA256(ss).digest() == "7f83b1657ff1fc53b92dc18148a1d65dfc2d4b1fa3d677284addd200126d9069");
    }

    return 0;
}
