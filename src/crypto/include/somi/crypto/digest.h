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

#ifndef NSSOMI_DIGEST_H
#define NSSOMI_DIGEST_H

#include <stddef.h>
#include <vector>
#include <string>
#include <string_view>
#include <istream>

// forward declaration
extern "C"
{
    typedef struct evp_md_ctx_st EVP_MD_CTX;
}

namespace somi
{

namespace crypto
{
/*
 * Base digest class
 */

class Digest
{
public:
    virtual ~Digest()
    {
    }

    virtual void update(const void* buffer, size_t length) = 0;

    virtual std::vector<unsigned char> final() = 0;

    void update(std::string_view data)
    {
        update(data.data(), data.size());
    }

    void update(std::istream& in);

    std::string digest(bool upcase = false);
};

/*
 * SHA1 digest via OpenSSL
 */
class DigestSHA1 : public Digest
{
public:
    DigestSHA1(const DigestSHA1&) = delete;
    DigestSHA1& operator=(const DigestSHA1&) = delete;

public:
    DigestSHA1();
    DigestSHA1(std::string_view data);
    DigestSHA1(std::istream& in);

    ~DigestSHA1() override;

    void update(const void* buffer, size_t length) override;

    std::vector<unsigned char> final() override;

private:
    EVP_MD_CTX* evp_mdctx_ = nullptr;
};

/*
 * SHA256 digest via OpenSSL
 */
class DigestSHA256 : public Digest
{
public:
    DigestSHA256(const DigestSHA256&) = delete;
    DigestSHA256& operator=(const DigestSHA256&) = delete;

public:
    DigestSHA256();
    DigestSHA256(std::string_view data);
    DigestSHA256(std::istream& in);

    ~DigestSHA256() override;

    void update(const void* buffer, size_t length) override;

    std::vector<unsigned char> final() override;

private:
    EVP_MD_CTX* evp_mdctx_ = nullptr;
};

/*
 * XXH64 digest class
 */
class DigestXXH64 : public Digest
{
public:
    DigestXXH64(const DigestXXH64&) = delete;
    DigestXXH64& operator=(const DigestXXH64&) = delete;

public:
    DigestXXH64();
    DigestXXH64(std::string_view data);
    DigestXXH64(std::istream& in);

    ~DigestXXH64() override;

    void update(const void* buffer, size_t length) override;

    std::vector<unsigned char> final() override;

protected:
    void* state_;
};

/*
 * XXH128 digest class
 */
class DigestXXH128 : public Digest
{
public:
    DigestXXH128(const DigestXXH64&) = delete;
    DigestXXH128& operator=(const DigestXXH64&) = delete;

public:
    DigestXXH128();

    ~DigestXXH128() override;

    void update(const void* buffer, size_t length) override;
    std::vector<unsigned char> final() override;

protected:
    void* state_;
};

}
}
#endif  // NSSOMI_DIGEST_H