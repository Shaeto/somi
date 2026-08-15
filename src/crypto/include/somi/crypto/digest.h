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