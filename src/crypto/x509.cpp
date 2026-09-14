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

#include <somi/crypto/x509.h>
#include <somi/crypto/error.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>
#include <openssl/bio.h>
#include <openssl/obj_mac.h>
#include <openssl/objects.h>
#include <openssl/types.h>
#include <stdio.h>
#include <functional>

namespace somi
{

namespace crypto
{

namespace x509
{

Certificate::Certificate() : m_cert(nullptr), m_free_cert(false)
{
}

Certificate::Certificate(native_handle_type cert)
{
    m_cert = cert;
    m_free_cert = false;
}

Certificate::~Certificate()
{
    free();
}

void Certificate::free()
{
    if (m_cert)
    {
        if (m_free_cert)
            X509_free(m_cert);
        m_cert = nullptr;
    }
}

OFCondition Certificate::readFile(const std::string& cert_file)
{
    FILE* fp = NULL;
    X509* cert = NULL;

    fp = fopen(cert_file.c_str(), "r");
    if (!fp)
    {
        return SOMI_CRYPTO_EC_FailedToLoadCertificate(("Failed to load certificate from file: " + cert_file).c_str());
    }

    cert = PEM_read_X509(fp, NULL, NULL, NULL);
    if (!cert)
    {
        fclose(fp);
        return SOMI_CRYPTO_EC_GenericOpenSSLError(ERR_get_error());
    }
    fclose(fp);

    free();
    m_cert = cert;
    m_free_cert = true;

    return EC_Normal;
}

OFCondition Certificate::readString(const std::string& cert)
{
    std::unique_ptr<BIO, std::function<void(BIO*)>> mem_bio(BIO_new(BIO_s_mem()),
        [](BIO* bio)
        {
            if (bio)
                BIO_free_all(bio);
        });

    if (!mem_bio)
        return EC_MemoryExhausted;

    if (BIO_write(mem_bio.get(), cert.data(), static_cast<int>(cert.length())) <= 0)
        return SOMI_CRYPTO_EC_FailedToLoadCertificate(("Failed to load certificate from string: " + cert).c_str());

    X509* ptr = PEM_read_bio_X509(mem_bio.get(), nullptr, 0, nullptr);
    if (!ptr)
        return SOMI_CRYPTO_EC_GenericOpenSSLError(ERR_get_error());

    free();
    m_cert = ptr;
    m_free_cert = true;

    return EC_Normal;
}

std::unique_ptr<Extension> Certificate::getExtension(int nid_ext) const
{
    if (!m_cert)
        return nullptr;

    auto ext_count = X509_get_ext_count(m_cert);
    for (auto i = 0; i < ext_count; i++)
    {
        auto e = X509_get_ext(m_cert, i);
        if (e)
        {
            auto o = X509_EXTENSION_get_object(e);
            if (o)
            {
                auto nid = OBJ_obj2nid(o);
                if (nid == nid_ext)
                {
                    char buf[1024];
                    int buf_len = sizeof(buf) - 1;

                    auto len = OBJ_obj2txt(buf, buf_len, o, 0);
                    if (len > 0)
                    {
                        std::string name(buf, static_cast<size_t>(len));

                        std::unique_ptr<Extension> ext = std::make_unique<Extension>();
                        ext->nid = nid;
                        ext->name = name;

                        if (X509_EXTENSION_get_critical(e))
                        {
                            ext->critical = true;
                        }

                        BIO* out = BIO_new(BIO_s_mem());
                        if (out)
                        {
                            X509V3_EXT_print(out, e, 0, 0);
                            len = BIO_read(out, buf, buf_len);
                            if (len > 0)
                            {
                                std::string value(buf, static_cast<size_t>(len));
                                ext->value = value;
                            }
                            BIO_free(out);
                        }
                        return ext;
                    }
                }
            }
        }
    }
    return nullptr;
}

Certificate::native_handle_type Certificate::getNativeHandle() const
{
    return m_cert;
}

std::string Certificate::skid() const
{
    std::unique_ptr<somi::crypto::x509::Extension> ext_skid = getExtension(NID_subject_key_identifier);
    if (ext_skid.get() == nullptr)
        return "";

    return ext_skid->value;
}

}
}
}