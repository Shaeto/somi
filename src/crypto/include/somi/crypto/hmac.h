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

#ifndef NSSOMI_HMAC_H
#define NSSOMI_HMAC_H

#include <stddef.h>
#include <vector>
#include <string>
#include <string_view>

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
 * Base HMAC (hash-based message authentication code) class
 */

class Hmac
{
public:
    virtual ~Hmac()
    {
    }

    virtual std::vector<unsigned char> compute(const void* key, size_t key_len, const void* data, size_t data_len) = 0;

    std::vector<unsigned char> compute(std::string_view key, std::string_view data)
    {
        return compute(key.data(), key.size(), data.data(), data.size());
    }

    // получить вычисленные данные в виде массива байт
    const std::vector<unsigned char>& get() const
    {
        return m_digest;
    }

    // получить вычисленные данные в виде hex строки
    std::string digest(bool upcase = false) const;

    // получить вычисленные данные в виде base64 строки
    std::string digest_base64() const;

protected:
    std::vector<unsigned char> m_digest;
};

/*
 * HMAC-SHA1
 */
class HmacSHA1 : public Hmac
{
public:
    HmacSHA1(const HmacSHA1&) = delete;
    HmacSHA1& operator=(const HmacSHA1&) = delete;

public:
    HmacSHA1();
    HmacSHA1(std::string_view key, std::string_view data);
    HmacSHA1(const std::vector<unsigned char>& key, std::string_view data);
    HmacSHA1(const std::vector<unsigned char>& key, const std::vector<unsigned char>& data);

    ~HmacSHA1() override
    {
    }

    std::vector<unsigned char> compute(const void* key, size_t key_len, const void* data, size_t data_len) override;

private:
    void compute_digest(const void* key, size_t key_len, const void* data, size_t data_len);
};

/*
 * HMAC-SHA256
 */
class HmacSHA256 : public Hmac
{
public:
    HmacSHA256(const HmacSHA256&) = delete;
    HmacSHA256& operator=(const HmacSHA256&) = delete;
    HmacSHA256(const std::vector<unsigned char>& key, std::string_view data);
    HmacSHA256(const std::vector<unsigned char>& key, const std::vector<unsigned char>& data);

public:
    HmacSHA256();
    HmacSHA256(std::string_view key, std::string_view data);

    ~HmacSHA256() override
    {
    }

    std::vector<unsigned char> compute(const void* key, size_t key_len, const void* data, size_t data_len) override;

private:
    void compute_digest(const void* key, size_t key_len, const void* data, size_t data_len);
};

/*
 * HMAC-SHA384
 */
class HmacSHA384 : public Hmac
{
public:
    HmacSHA384(const HmacSHA384&) = delete;
    HmacSHA384& operator=(const HmacSHA384&) = delete;
    HmacSHA384(const std::vector<unsigned char>& key, std::string_view data);
    HmacSHA384(const std::vector<unsigned char>& key, const std::vector<unsigned char>& data);

public:
    HmacSHA384();
    HmacSHA384(std::string_view key, std::string_view data);

    ~HmacSHA384() override
    {
    }

    std::vector<unsigned char> compute(const void* key, size_t key_len, const void* data, size_t data_len) override;

private:
    void compute_digest(const void* key, size_t key_len, const void* data, size_t data_len);
};

/*
 * HMAC-SHA512
 */
class HmacSHA512 : public Hmac
{
public:
    HmacSHA512(const HmacSHA512&) = delete;
    HmacSHA512& operator=(const HmacSHA512&) = delete;
    HmacSHA512(const std::vector<unsigned char>& key, std::string_view data);
    HmacSHA512(const std::vector<unsigned char>& key, const std::vector<unsigned char>& data);

public:
    HmacSHA512();
    HmacSHA512(std::string_view key, std::string_view data);

    ~HmacSHA512() override
    {
    }

    std::vector<unsigned char> compute(const void* key, size_t key_len, const void* data, size_t data_len) override;

private:
    void compute_digest(const void* key, size_t key_len, const void* data, size_t data_len);
};

}
}
#endif  // NSSOMI_HMAC_H