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

#include <somi/crypto/random.h>
#include <somi/utils/encode.h>

#include <vector>
#include <openssl/rand.h>

namespace somi
{

namespace crypto
{

bool Random::generate_base64(unsigned int len, std::string& str) noexcept
{
    if (len == 0)
        return false;

    try
    {
        std::vector<unsigned char> bytes(len);

        int rc = RAND_bytes(bytes.data(), static_cast<int>(bytes.size()));

        if (rc == 0)
            return false;

        str = Base64Encode(bytes);
    }
    catch (...)
    {
        return false;
    }
    return true;
}

bool Random::generate_base64u(unsigned int len, std::string& str) noexcept
{
    if (len == 0)
        return false;

    try
    {
        std::vector<unsigned char> bytes(len);

        int rc = RAND_bytes(bytes.data(), static_cast<int>(bytes.size()));

        if (rc == 0)
            return false;

        str = Base64UEncode(bytes);
    }
    catch (...)
    {
        return false;
    }
    return true;
}

}  // namespace somi
}  // namespace crypto
