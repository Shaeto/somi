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
#include <somi/crypto/evp.h>
#include <dcmtk/ofstd/ofcond.h>
#include <filesystem>
#include <string>

NSTEST(PKEY)
{
    {
        somi::crypto::evp::PKey pkey;

        NSCHECK(pkey.readFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "cert001.key").good());
        NSCHECK(pkey.getNativeHandle() != nullptr);
    }

    {
        somi::crypto::evp::PKey pkey;

        NSCHECK(
            pkey.readFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "cert001p.key", "Hello World!").good());
        NSCHECK(pkey.getNativeHandle() != nullptr);
    }

    {
        std::string key;
        NSCHECK(TESTMAN.readDataFile("cert001.key", key));

        somi::crypto::evp::PKey pkey;
        NSCHECK(pkey.readString(key).good());
        NSCHECK(pkey.getNativeHandle() != nullptr);
    }

    {
        std::string key;
        NSCHECK(TESTMAN.readDataFile("cert001p.key", key));

        somi::crypto::evp::PKey pkey;
        NSCHECK(pkey.readString(key, "Hello World!").good());
        NSCHECK(pkey.getNativeHandle() != nullptr);
    }

    return 0;
}

NSTEST(DHPARAMS)
{
    {
        somi::crypto::evp::DHParams dhp;

        NSCHECK(dhp.readFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "dhp2048.pem").good());
        NSCHECK(dhp.getNativeHandle() != nullptr);
    }

    {
        somi::crypto::evp::DHParams dhp;

        NSCHECK(dhp.readFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "dhp2048.pem").good());
        NSCHECK(dhp.getNativeHandle() != nullptr);
    }

    return 0;
}
