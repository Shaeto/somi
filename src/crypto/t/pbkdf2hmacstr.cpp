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
