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

#ifndef NSSOMI_CRYPTO_EVP_H
#define NSSOMI_CRYPTO_EVP_H

#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/config/osconfig.h>
#include <string>
#include <memory>

// forward declaration
extern "C"
{
    typedef struct evp_pkey_st EVP_PKEY;
#ifndef HAVE_OPENSSL_PROTOTYPE_SSL_CTX_SET0_TMP_DH_PKEY
    typedef struct dh_st DH;
#endif
}

namespace somi
{

namespace crypto
{

namespace evp
{

// криптографический ключ
class PKey
{
public:
    typedef EVP_PKEY* native_handle_type;

public:
    PKey();

    PKey(native_handle_type key);

    virtual ~PKey();

    // read key from PEM file
    OFCondition readFile(const std::string& key_file, const std::string& password = "");

    // read key from PEM string
    OFCondition readString(const std::string& key, const std::string& password = "");

    void free();

    native_handle_type getNativeHandle() const;

private:
    // key native handle
    native_handle_type m_key;
    // should we free key in destructor?
    bool m_free_key;
};

// параметры Диффи-Хеллмана (DH)
class DHParams
{
public:
#ifdef HAVE_OPENSSL_PROTOTYPE_SSL_CTX_SET0_TMP_DH_PKEY
    typedef EVP_PKEY* native_handle_type;
#else
    typedef DH* native_handle_type;
#endif

public:
    DHParams();

    DHParams(native_handle_type key);

    virtual ~DHParams();

    // read DH parameters from PEM file
    OFCondition readFile(const std::string& dhfile);

    // read DH parameters from PEM string
    OFCondition readString(const std::string& dhparams);

    void free();

    // get native DH params handle
    native_handle_type getNativeHandle() const;

    // detach native DH params handle, object loses owning
    native_handle_type detachNativeHandle();

private:
    // DH params native handle
    native_handle_type m_dh;
    // should we free parameters in destructor?
    bool m_free_dh;
};

}
}
}
#endif  // NSSOMI_CRYPTO_EVP_H