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

#include <somi/crypto/pbkdf2hmacstr.h>
#include <somi/crypto/random.h>
#include <somi/utils/decode.h>
#include <somi/utils/encode.h>
#include <somi/utils/strutil.h>
#include <openssl/evp.h>
#include <openssl/types.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#define SEPARATOR "$"
#define SALTLEN 32

namespace somi
{

namespace crypto
{

PBKDF2_HMAC_String::PBKDF2_HMAC_String(std::string_view key)
{
    if (key.length() == 0)
    {
        // we allow empty key, in this case both compare operators will fail
        m_iterations = 0;
        return;
    }

    auto tokens = somi::strutil::split(key, "$");

    if (tokens.size() == 0)
        throw std::invalid_argument("Unknown key type");

    std::string key_type = tokens[0];

    if (key_type == "PBKDF2")
    {
        if (tokens.size() != 5)
            throw std::invalid_argument("Invalid PBKDF2 key structure");

        m_digest = tokens[1];

        if (m_digest != "sha256" && m_digest != "sha512")
            throw std::invalid_argument("Invalid message digest function name");

        m_iterations = static_cast<unsigned int>(std::stoul(tokens[2]));
        if (m_iterations < 500 || m_iterations > 1000000)
            throw std::invalid_argument("Invalid number of iterations");

        m_salt = tokens[3];
        if (m_salt.length() == 0)
            throw std::invalid_argument("Invalid salt");

        m_key = Base64Decode(tokens[4]);
        if (m_key.empty())
            throw std::invalid_argument("Invalid key");
    }
    else
    {
        throw std::invalid_argument("Uknown key type");
    }

    m_pbkdf2_key = key;
}

PBKDF2_HMAC_String::PBKDF2_HMAC_String(
    std::string_view digest, unsigned int iterations, unsigned int key_length, std::string_view value)
{
    if (value.length() == 0)
    {
        // empty key in case of empty value
        m_iterations = 0;
        return;
    }

    if (!somi::crypto::Random::generate_base64(SALTLEN, m_salt))
        throw std::runtime_error("Cannot get random bytes for salt");

    m_key = make_key(digest, iterations, key_length, m_salt, value);

    m_iterations = iterations;
    m_digest = digest;

    m_pbkdf2_key = std::string("PBKDF2$") + std::string(m_digest) + "$" + std::to_string(m_iterations) + "$"
        + std::string(m_salt) + "$" + Base64Encode(m_key);
}

PBKDF2_HMAC_String::PBKDF2_HMAC_String(
    std::string_view digest, unsigned int iterations, unsigned int key_length, std::string_view salt, std::string_view value)
{
    if (value.length() == 0)
    {
        // empty key in case of empty value
        m_iterations = 0;
        return;
    }

    m_salt = salt;
    if (m_salt.length() == 0)
        throw std::invalid_argument("Invalid salt");

    m_key = make_key(digest, iterations, key_length, m_salt, value);

    m_iterations = iterations;
    m_digest = digest;

    m_pbkdf2_key = std::string("PBKDF2$") + std::string(m_digest) + "$" + std::to_string(m_iterations) + "$"
        + std::string(m_salt) + "$" + Base64Encode(m_key);
}

std::string PBKDF2_HMAC_String::key_base64() const
{
    return Base64Encode(m_key);
}

std::string PBKDF2_HMAC_String::make_key(
    std::string_view digest, unsigned int iterations, unsigned int key_length, std::string_view salt, std::string_view value)
{
    int rc;
    unsigned char bkey[128];

    using namespace std::literals;

    if (iterations < 500 || iterations > 1000000)
        throw std::invalid_argument("Invalid number of iterations");

    if (key_length < 32 || key_length > 64)
        throw std::invalid_argument("Invalid key length");

    const EVP_MD* md = nullptr;

    if (digest == "sha256")
    {
        md = EVP_sha256();
    }
    else if (digest == "sha512")
    {
        md = EVP_sha512();
    }

    if (md == nullptr)
        throw std::invalid_argument("Invalid message digest function name");

    rc = PKCS5_PBKDF2_HMAC(value.data(),
        static_cast<int>(value.length()),
        reinterpret_cast<const unsigned char*>(salt.data()),
        static_cast<int>(salt.length()),
        static_cast<int>(iterations),
        md,
        static_cast<int>(key_length),
        bkey);

    if (rc == 0)
        throw std::runtime_error("Failed to derive a PBKDF2-HMAC key");

    return std::string(reinterpret_cast<char*>(bkey), key_length);
}

bool PBKDF2_HMAC_String::operator==(std::string_view value) const
{
    if (m_iterations == 0)
        return false;

    return m_key == make_key(m_digest, m_iterations, static_cast<unsigned int>(m_key.size()), m_salt, value);
}

bool PBKDF2_HMAC_String::operator!=(std::string_view value) const
{
    if (m_iterations == 0)
        return true;

    return !operator==(value);
}

}
}
