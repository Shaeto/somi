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

#include <somi/crypto/evp.h>
#include <somi/crypto/error.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/bio.h>
#include <openssl/types.h>
#include <stdio.h>
#include <functional>
#include <memory>

namespace somi
{

namespace crypto
{

namespace evp
{

PKey::PKey() : m_key(nullptr), m_free_key(false)
{
}

PKey::PKey(native_handle_type key)
{
    m_key = key;
    m_free_key = false;
}

PKey::~PKey()
{
    free();
}

void PKey::free()
{
    if (m_key)
    {
        if (m_free_key)
            EVP_PKEY_free(m_key);
        m_key = nullptr;
    }
}

OFCondition PKey::readFile(const std::string& key_file, const std::string& password)
{
    FILE* fp = NULL;

    fp = fopen(key_file.c_str(), "r");
    if (!fp)
    {
        return SOMI_CRYPTO_EC_FailedToLoadPrivateKey(("Failed to load private key from file: " + key_file).c_str());
    }

    EVP_PKEY* key = PEM_read_PrivateKey(fp, NULL, NULL, password.empty() ? nullptr : const_cast<char*>(password.c_str()));
    if (!key)
    {
        fclose(fp);
        return SOMI_CRYPTO_EC_FailedToLoadPrivateKey(("Failed to load private key from file: " + key_file).c_str());
    }
    fclose(fp);

    free();
    m_key = key;
    m_free_key = true;

    return EC_Normal;
}

OFCondition PKey::readString(const std::string& key, const std::string& password)
{
    std::unique_ptr<BIO, std::function<void(BIO*)>> mem_bio(BIO_new(BIO_s_mem()),
        [](BIO* bio)
        {
            if (bio)
                BIO_free_all(bio);
        });

    if (!mem_bio)
        return EC_MemoryExhausted;

    if (BIO_write(mem_bio.get(), key.data(), static_cast<int>(key.length())) <= 0)
        return SOMI_CRYPTO_EC_FailedToLoadPrivateKey(("Failed to load private key from string: " + key).c_str());

    EVP_PKEY* ptr
        = PEM_read_bio_PrivateKey(mem_bio.get(), nullptr, 0, password.empty() ? nullptr : const_cast<char*>(password.c_str()));
    if (!ptr)
        return SOMI_CRYPTO_EC_GenericOpenSSLError(ERR_get_error());

    free();
    m_key = ptr;
    m_free_key = true;

    return EC_Normal;
}

PKey::native_handle_type PKey::getNativeHandle() const
{
    return m_key;
}

DHParams::DHParams() : m_dh(nullptr), m_free_dh(false)
{
}

DHParams::DHParams(native_handle_type dh)
{
    m_dh = dh;
    m_free_dh = false;
}

DHParams::~DHParams()
{
    free();
}

void DHParams::free()
{
    if (m_dh)
    {
#ifdef HAVE_OPENSSL_PROTOTYPE_SSL_CTX_SET0_TMP_DH_PKEY
        if (m_free_dh)
            EVP_PKEY_free(m_dh);
#else
        if (m_free_dh)
            DH_free(m_dh);
#endif
        m_dh = nullptr;
    }
}

OFCondition DHParams::readFile(const std::string& dhfile)
{
    std::unique_ptr<BIO, std::function<void(BIO*)>> file_bio(BIO_new_file(dhfile.c_str(), "r"),
        [](BIO* bio)
        {
            if (bio)
                BIO_free(bio);
        });

    if (!file_bio)
    {
        return SOMI_CRYPTO_EC_FailedToLoadPrivateKey(("Failed to load DH parameters from file: " + dhfile).c_str());
    }

    DHParams::native_handle_type ptr;

#ifdef HAVE_OPENSSL_PROTOTYPE_SSL_CTX_SET0_TMP_DH_PKEY
    ptr = PEM_read_bio_Parameters(file_bio.get(), nullptr);
#else
    ptr = PEM_read_bio_DHparams(file_bio.get(), NULL, NULL, NULL);
#endif

    if (!ptr)
        return SOMI_CRYPTO_EC_GenericOpenSSLError(ERR_get_error());

    free();
    m_dh = ptr;
    m_free_dh = true;

    return EC_Normal;
}

OFCondition DHParams::readString(const std::string& dhparams)
{
    std::unique_ptr<BIO, std::function<void(BIO*)>> mem_bio(BIO_new(BIO_s_mem()),
        [](BIO* bio)
        {
            if (bio)
                BIO_free_all(bio);
        });

    if (!mem_bio)
        return EC_MemoryExhausted;

    if (BIO_write(mem_bio.get(), dhparams.data(), static_cast<int>(dhparams.length())) <= 0)
        return SOMI_CRYPTO_EC_FailedToLoadPrivateKey(("Failed to load DH parameters from string: " + dhparams).c_str());

    DHParams::native_handle_type ptr;

#ifdef HAVE_OPENSSL_PROTOTYPE_SSL_CTX_SET0_TMP_DH_PKEY
    ptr = PEM_read_bio_Parameters(mem_bio.get(), nullptr);
#else
    ptr = PEM_read_bio_DHparams(mem_bio.get(), NULL, NULL, NULL);
#endif

    if (!ptr)
        return SOMI_CRYPTO_EC_GenericOpenSSLError(ERR_get_error());

    free();
    m_dh = ptr;
    m_free_dh = true;

    return EC_Normal;
}

DHParams::native_handle_type DHParams::getNativeHandle() const
{
    return m_dh;
}

DHParams::native_handle_type DHParams::detachNativeHandle()
{
    m_free_dh = false;
    return m_dh;
}

}
}
}