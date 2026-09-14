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