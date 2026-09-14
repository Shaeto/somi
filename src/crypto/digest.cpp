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

#include <somi/crypto/digest.h>
#include <openssl/evp.h>
#include <somi/crypto/xxhash/xxhash.h>
#include <openssl/opensslv.h>

namespace somi
{

namespace crypto
{

std::string Digest::digest(bool upcase)
{
    std::vector<unsigned char> v = final();

    std::string s;
    static const char* hexU = "0123456789ABCDEF";
    static const char* hexL = "0123456789abcdef";

    const char* hex = upcase ? hexU : hexL;

    s.reserve(v.size() * 2);

    for (auto i = v.begin(); i != v.end(); i++)
    {
        unsigned char uc = (*i);
        s += hex[(uc >> 4) & 0xf];
        s += hex[uc & 0xf];
    }

    return s;
}

void Digest::update(std::istream& in)
{
    const std::streamsize BLOCK_SIZE = 1024;
    std::vector<char> buffer(BLOCK_SIZE);

    while (in)
    {
        in.read(buffer.data(), BLOCK_SIZE);

        std::streamsize bytesRead = in.gcount();

        if (bytesRead > 0)
        {
            update(buffer.data(), static_cast<size_t>(bytesRead));
        }
    }
}

DigestSHA1::DigestSHA1()
{
#if OPENSSL_VERSION_NUMBER > 0x10100000L
    evp_mdctx_ = EVP_MD_CTX_new();
#else
    evp_mdctx_ = EVP_MD_CTX_create();
#endif

    if (evp_mdctx_)
    {
        EVP_DigestInit_ex(evp_mdctx_, EVP_sha1(), NULL);
    }
}

DigestSHA1::DigestSHA1(std::string_view data) : DigestSHA1()
{
    Digest::update(data);
}

DigestSHA1::DigestSHA1(std::istream& in) : DigestSHA1()
{
    Digest::update(in);
}

DigestSHA1::~DigestSHA1()
{
    if (evp_mdctx_)
    {
#if OPENSSL_VERSION_NUMBER > 0x10100000L
        EVP_MD_CTX_free(evp_mdctx_);
#else
        EVP_MD_CTX_destroy(evp_mdctx_);
#endif
    }
}

void DigestSHA1::update(const void* buffer, size_t length)
{
    if (evp_mdctx_ && buffer)
    {
        EVP_DigestUpdate(evp_mdctx_, buffer, length);
    }
}


std::vector<unsigned char> DigestSHA1::final()
{
    std::vector<unsigned char> v(EVP_MAX_MD_SIZE, 0);
    if (evp_mdctx_)
    {
        unsigned int md_len = 0;
        EVP_DigestFinal_ex(evp_mdctx_, v.data(), &md_len);
        v.resize(md_len);
    }
    return v;
}

DigestSHA256::DigestSHA256()
{
#if OPENSSL_VERSION_NUMBER > 0x10100000L
    evp_mdctx_ = EVP_MD_CTX_new();
#else
    evp_mdctx_ = EVP_MD_CTX_create();
#endif

    if (evp_mdctx_)
    {
        EVP_DigestInit_ex(evp_mdctx_, EVP_sha256(), NULL);
    }
}

DigestSHA256::DigestSHA256(std::string_view data) : DigestSHA256()
{
    Digest::update(data);
}

DigestSHA256::DigestSHA256(std::istream& in) : DigestSHA256()
{
    Digest::update(in);
}

DigestSHA256::~DigestSHA256()
{
    if (evp_mdctx_)
    {
#if OPENSSL_VERSION_NUMBER > 0x10100000L
        EVP_MD_CTX_free(evp_mdctx_);
#else
        EVP_MD_CTX_destroy(evp_mdctx_);
#endif
    }
}

void DigestSHA256::update(const void* buffer, size_t length)
{
    if (evp_mdctx_ && buffer)
    {
        EVP_DigestUpdate(evp_mdctx_, buffer, length);
    }
}

std::vector<unsigned char> DigestSHA256::final()
{
    std::vector<unsigned char> v(EVP_MAX_MD_SIZE, 0);
    if (evp_mdctx_)
    {
        unsigned int md_len = 0;
        EVP_DigestFinal_ex(evp_mdctx_, v.data(), &md_len);
        v.resize(md_len);
    }
    return v;
}

/*
 * XXH64 digect class
 */
DigestXXH64::DigestXXH64()
{
    state_ = reinterpret_cast<void*>(XXH64_createState());
    if (state_)
    {
        XXH64_hash_t const seed = 0; /* or any other value */
        XXH64_reset(reinterpret_cast<XXH64_state_t*>(state_), seed);
    }
}

DigestXXH64::DigestXXH64(std::string_view data) : DigestXXH64()
{
    Digest::update(data);
}

DigestXXH64::DigestXXH64(std::istream& in) : DigestXXH64()
{
    Digest::update(in);
}

DigestXXH64::~DigestXXH64()
{
    if (state_)
        XXH64_freeState(reinterpret_cast<XXH64_state_t*>(state_));
}

void DigestXXH64::update(const void* buffer, size_t length)
{
    if (state_)
        XXH64_update(reinterpret_cast<XXH64_state_t*>(state_), buffer, length);
}

std::vector<unsigned char> DigestXXH64::final()
{
    std::vector<unsigned char> v(8, 0);
    if (state_)
    {
        // Produce the final hash value
        XXH64_hash_t const hash = XXH64_digest(reinterpret_cast<XXH64_state_t*>(state_));
        for (size_t i = 0; i < 8; i++)
        {
            v[7 - i] = (hash >> (i * 8)) & 255;
        }
    }
    return v;
}

/*
 * XXH128 digect class
 */
DigestXXH128::DigestXXH128()
{
    state_ = XXH3_createState();
    if (state_)
    {
        XXH3_128bits_reset(reinterpret_cast<XXH3_state_t*>(state_));
    }
}

DigestXXH128::~DigestXXH128()
{
    if (state_)
        XXH3_freeState(reinterpret_cast<XXH3_state_t*>(state_));
}

void DigestXXH128::update(const void* buffer, size_t length)
{
    if (state_)
        XXH3_128bits_update(reinterpret_cast<XXH3_state_t*>(state_), buffer, length);
}

std::vector<unsigned char> DigestXXH128::final()
{
    std::vector<unsigned char> v(16, 0);
    if (state_)
    {
        // Produce the final hash value
        XXH128_hash_t const hash = XXH3_128bits_digest(reinterpret_cast<XXH3_state_t*>(state_));
        for (size_t i = 0; i < 8; i++)
        {
            v[7 - i] = (hash.high64 >> (i * 8)) & 255;
            v[15 - i] = (hash.low64 >> (i * 8)) & 255;
        }
    }
    return v;
}

}
}
