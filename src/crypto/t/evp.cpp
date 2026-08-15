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
