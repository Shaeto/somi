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
