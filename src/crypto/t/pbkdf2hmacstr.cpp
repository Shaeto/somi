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
#include <somi/crypto/pbkdf2hmacstr.h>
#include <string>

// openssl kdf -binary -kdfopt digest:SHA256 -kdfopt "pass:Hello World!" -kdfopt salt:1234567890= -kdfopt iter:300000 -keylen 32
// PBKDF2 | openssl base64
NSTEST(PBKDF2_HMAC_SHA256_String)
{
    somi::crypto::PBKDF2_HMAC_String password("sha256", 300000, 32, "1234567890=", "Hello World!");

    NSCHECK(password.key() == "PBKDF2$sha256$300000$1234567890=$D+cBXSeIReUBa4SAXvccpXaHWlVbyyvrIVaSEh94cSw=");

    NSCHECK(password == "Hello World!");
    NSCHECK(password != "Hello World!!");
    NSCHECK(password.key_base64() == "D+cBXSeIReUBa4SAXvccpXaHWlVbyyvrIVaSEh94cSw=");

    somi::crypto::PBKDF2_HMAC_String password2("PBKDF2$sha256$300000$1234567890=$D+cBXSeIReUBa4SAXvccpXaHWlVbyyvrIVaSEh94cSw=");

    NSCHECK(password2.key() == "PBKDF2$sha256$300000$1234567890=$D+cBXSeIReUBa4SAXvccpXaHWlVbyyvrIVaSEh94cSw=");

    NSCHECK(password2 == "Hello World!");
    NSCHECK(password2 != "Hello World!!");

    somi::crypto::PBKDF2_HMAC_String password3("sha256", 300000, 32, "Hello World!");

    NSCHECK(password3.key().length() > 0);

    return 0;
}

// openssl kdf -binary -kdfopt digest:SHA512 -kdfopt "pass:Hello World!" -kdfopt salt:1234567890= -kdfopt iter:300000 -keylen 64
// PBKDF2 | openssl base64
NSTEST(PBKDF2_HMAC_SHA512_String)
{
    somi::crypto::PBKDF2_HMAC_String password("sha512", 300000, 64, "1234567890=", "Hello World!");

    NSCHECK(password.key()
        == "PBKDF2$sha512$300000$1234567890=$VlXnikKatwthM5L++SMrxyIeVBLfK7J6Jb56tsw2yoHUNTLUoO4NMPJSgA7xi+uJMLGS+Z45o7nOfDwsOE684A==");

    NSCHECK(password == "Hello World!");
    NSCHECK(password != "Hello World!!");

    somi::crypto::PBKDF2_HMAC_String password2(
        "PBKDF2$sha512$300000$1234567890=$VlXnikKatwthM5L++SMrxyIeVBLfK7J6Jb56tsw2yoHUNTLUoO4NMPJSgA7xi+uJMLGS+Z45o7nOfDwsOE684A==");

    NSCHECK(password2.key()
        == "PBKDF2$sha512$300000$1234567890=$VlXnikKatwthM5L++SMrxyIeVBLfK7J6Jb56tsw2yoHUNTLUoO4NMPJSgA7xi+uJMLGS+Z45o7nOfDwsOE684A==");

    NSCHECK(password2 == "Hello World!");
    NSCHECK(password2 != "Hello World!!");

    somi::crypto::PBKDF2_HMAC_String password3("sha512", 300000, 64, "Hello World!");

    NSCHECK(password3.key().length() > 0);

    return 0;
}
