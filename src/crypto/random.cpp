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

}  // namespace somi
}  // namespace crypto
