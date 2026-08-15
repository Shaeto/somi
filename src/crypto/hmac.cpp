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

#include <somi/crypto/hmac.h>
#include <somi/utils/encode.h>
#include <openssl/hmac.h>
#include <openssl/evp.h>

namespace somi
{

namespace crypto
{

std::string Hmac::digest(bool upcase) const
{
    std::string s;
    static const char* hexU = "0123456789ABCDEF";
    static const char* hexL = "0123456789abcdef";

    const char* hex = upcase ? hexU : hexL;

    s.reserve(m_digest.size() * 2);

    for (auto i = m_digest.cbegin(); i != m_digest.cend(); i++)
    {
        unsigned char uc = (*i);
        s += hex[(uc >> 4) & 0xf];
        s += hex[uc & 0xf];
    }

    return s;
}

std::string Hmac::digest_base64() const
{
    return Base64Encode(m_digest);
}

HmacSHA1::HmacSHA1()
{
}

HmacSHA1::HmacSHA1(std::string_view key, std::string_view data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

HmacSHA1::HmacSHA1(const std::vector<unsigned char>& key, std::string_view data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

HmacSHA1::HmacSHA1(const std::vector<unsigned char>& key, const std::vector<unsigned char>& data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

std::vector<unsigned char> HmacSHA1::compute(const void* key, size_t key_len, const void* data, size_t data_len)
{
    compute_digest(key, key_len, data, data_len);
    return m_digest;
}

void HmacSHA1::compute_digest(const void* key, size_t key_len, const void* data, size_t data_len)
{
    unsigned int digest_len;
    const unsigned char* key_ = reinterpret_cast<const unsigned char*>(key);
    const unsigned char* data_ = reinterpret_cast<const unsigned char*>(data);

    m_digest.resize(EVP_MAX_MD_SIZE, 0);

    // The HMAC function computes the HMAC-SHA1
    HMAC(EVP_sha1(),                // The hash function to use
        key_,                       // The secret key
        static_cast<int>(key_len),  // The length of the key
        data_,                      // The data to hash
        data_len,                   // The length of the data
        m_digest.data(),            // Output buffer for the digest
        &digest_len                 // Output for the length of the digest
    );
    m_digest.resize(digest_len);
}

HmacSHA256::HmacSHA256()
{
}

HmacSHA256::HmacSHA256(std::string_view key, std::string_view data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

HmacSHA256::HmacSHA256(const std::vector<unsigned char>& key, std::string_view data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

HmacSHA256::HmacSHA256(const std::vector<unsigned char>& key, const std::vector<unsigned char>& data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

std::vector<unsigned char> HmacSHA256::compute(const void* key, size_t key_len, const void* data, size_t data_len)
{
    compute_digest(key, key_len, data, data_len);
    return m_digest;
}

void HmacSHA256::compute_digest(const void* key, size_t key_len, const void* data, size_t data_len)
{
    unsigned int digest_len;
    const unsigned char* key_ = reinterpret_cast<const unsigned char*>(key);
    const unsigned char* data_ = reinterpret_cast<const unsigned char*>(data);

    m_digest.resize(EVP_MAX_MD_SIZE, 0);

    // The HMAC function computes the HMAC-SHA256
    HMAC(EVP_sha256(),              // The hash function to use
        key_,                       // The secret key
        static_cast<int>(key_len),  // The length of the key
        data_,                      // The data to hash
        data_len,                   // The length of the data
        m_digest.data(),            // Output buffer for the digest
        &digest_len                 // Output for the length of the digest
    );
    m_digest.resize(digest_len);
}

HmacSHA384::HmacSHA384()
{
}

HmacSHA384::HmacSHA384(std::string_view key, std::string_view data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

HmacSHA384::HmacSHA384(const std::vector<unsigned char>& key, std::string_view data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

HmacSHA384::HmacSHA384(const std::vector<unsigned char>& key, const std::vector<unsigned char>& data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

std::vector<unsigned char> HmacSHA384::compute(const void* key, size_t key_len, const void* data, size_t data_len)
{
    compute_digest(key, key_len, data, data_len);
    return m_digest;
}

void HmacSHA384::compute_digest(const void* key, size_t key_len, const void* data, size_t data_len)
{
    unsigned int digest_len;
    const unsigned char* key_ = reinterpret_cast<const unsigned char*>(key);
    const unsigned char* data_ = reinterpret_cast<const unsigned char*>(data);

    m_digest.resize(EVP_MAX_MD_SIZE, 0);

    // The HMAC function computes the HMAC-SHA384
    HMAC(EVP_sha384(),              // The hash function to use
        key_,                       // The secret key
        static_cast<int>(key_len),  // The length of the key
        data_,                      // The data to hash
        data_len,                   // The length of the data
        m_digest.data(),            // Output buffer for the digest
        &digest_len                 // Output for the length of the digest
    );
    m_digest.resize(digest_len);
}

HmacSHA512::HmacSHA512()
{
}

HmacSHA512::HmacSHA512(std::string_view key, std::string_view data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

HmacSHA512::HmacSHA512(const std::vector<unsigned char>& key, std::string_view data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

HmacSHA512::HmacSHA512(const std::vector<unsigned char>& key, const std::vector<unsigned char>& data)
{
    compute_digest(key.data(), key.size(), data.data(), data.size());
}

std::vector<unsigned char> HmacSHA512::compute(const void* key, size_t key_len, const void* data, size_t data_len)
{
    compute_digest(key, key_len, data, data_len);
    return m_digest;
}

void HmacSHA512::compute_digest(const void* key, size_t key_len, const void* data, size_t data_len)
{
    unsigned int digest_len;
    const unsigned char* key_ = reinterpret_cast<const unsigned char*>(key);
    const unsigned char* data_ = reinterpret_cast<const unsigned char*>(data);

    m_digest.resize(EVP_MAX_MD_SIZE, 0);

    // The HMAC function computes the HMAC-SHA512
    HMAC(EVP_sha512(),              // The hash function to use
        key_,                       // The secret key
        static_cast<int>(key_len),  // The length of the key
        data_,                      // The data to hash
        data_len,                   // The length of the data
        m_digest.data(),            // Output buffer for the digest
        &digest_len                 // Output for the length of the digest
    );
    m_digest.resize(digest_len);
}

}
}
