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

#include <somi/properties/classes/cryptokeytable.h>
#include <somi/properties/error.h>
#include <somi/crypto/digest.h>
#include <openssl/pem.h>
#include <openssl/bio.h>
#include <openssl/x509.h>
#include <dcmtk/ofstd/ofcond.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/obj_mac.h>
#include <openssl/objects.h>
#include <openssl/types.h>
#include <stddef.h>
#include <somi/error.h>
#include <somi/properties/cryptokeyentry.h>
#include <somi/properties/index.h>
#include <somi/properties/table.h>
#include <sstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace somi
{

namespace props
{

namespace Classes
{

OFCondition CryptoKeyTable::create(entry_type& entry) const
{
    OFCondition cond = Table<CryptoKeyEntry, NumericIndex>::create(entry);
    if (cond.bad())
        return cond;

    if (entry.fingerprint.empty())
    {
        return read_key_properties(entry);
    }

    return cond;
}

static OFCondition read_private_key(std::istream& stream, EVP_PKEY*& x)
{
    BIO* mem_bio = BIO_new(BIO_s_mem());
    if (!mem_bio)
        return EC_MemoryExhausted;

    char buf[4096];
    while (!stream.eof())
    {
        stream.read(buf, 4096);

        auto gcount = stream.gcount();

        if (gcount > 0)
        {
            if (BIO_write(mem_bio, buf, static_cast<int>(gcount)) <= 0)
            {
                BIO_free_all(mem_bio);
                return EC_IllegalParameter;
            }
        }
    }

    x = PEM_read_bio_PrivateKey(mem_bio, nullptr, 0, nullptr);
    BIO_free_all(mem_bio);

    return x == nullptr ? EC_IllegalParameter : EC_Normal;
}

static inline std::vector<unsigned char> PKEY_get_fingerprint(const ::EVP_PKEY* key)
{
    if (!key)
        return {};

    unsigned char* key_der = nullptr;
    int key_der_len;
    key_der_len = i2d_PrivateKey(key, &key_der);
    if (key_der_len <= 0)
    {
        if (key_der)
            OPENSSL_free(key_der);
        return {};
    }

    somi::crypto::DigestSHA256 digest;
    digest.update(key_der, static_cast<size_t>(key_der_len));
    OPENSSL_free(key_der);

    return digest.final();
}

static inline std::vector<unsigned char> PKEY_get_pubkey_fingerprint(const ::EVP_PKEY* key)
{
    if (!key)
        return {};

    unsigned char* pubkey_der = nullptr;
    int pubkey_der_len;
    pubkey_der_len = i2d_PUBKEY(key, &pubkey_der);
    if (pubkey_der_len <= 0)
    {
        if (pubkey_der)
            OPENSSL_free(pubkey_der);
        return {};
    }

    somi::crypto::DigestSHA256 digest;
    digest.update(pubkey_der, static_cast<size_t>(pubkey_der_len));
    OPENSSL_free(pubkey_der);

    return digest.final();
}

static inline std::string uint8_to_hex(unsigned char b)
{
    std::string r;
    r.reserve(2);
    static const char* hex = "0123456789ABCDEF";

    r += hex[(b >> 4) & 0xf];
    r += hex[b & 0xf];
    return r;
}

OFCondition CryptoKeyTable::read_key_properties(entry_type& entry) const
{
    EVP_PKEY* pk = nullptr;

    std::istringstream iss(entry.uri);
    OFCondition cond = read_private_key(iss, pk);
    if (cond.bad())
        return cond;

    std::unique_ptr<EVP_PKEY, std::function<void(EVP_PKEY*)>> key{ pk,
        [](EVP_PKEY* pk_)
        {
            EVP_PKEY_free(pk_);
        } };

    {
        auto pknid = EVP_PKEY_get_id(key.get());
        if (pknid > 0 && pknid != NID_undef)
        {
            auto keyalg = OBJ_nid2sn(pknid);
            if (keyalg)
            {
                entry.alg = keyalg;
            }
        }
        entry.size = static_cast<unsigned int>(EVP_PKEY_get_bits(key.get()));
    }

    {
        auto fpv = PKEY_get_pubkey_fingerprint(key.get());
        if (fpv.size())
        {
            entry.pubkeyfingerprint.reserve(3 * fpv.size() + 16);
            entry.pubkeyfingerprint = "SHA256";
            for (auto b : fpv)
            {
                if (entry.pubkeyfingerprint.length())
                    entry.pubkeyfingerprint += ':';
                entry.pubkeyfingerprint += uint8_to_hex(b);
            }
        }
    }

    {
        auto fpv = PKEY_get_fingerprint(key.get());
        if (fpv.size())
        {
            entry.fingerprint.reserve(3 * fpv.size() + 16);
            entry.fingerprint = "SHA256";
            for (auto b : fpv)
            {
                if (entry.fingerprint.length())
                    entry.fingerprint += ':';
                entry.fingerprint += uint8_to_hex(b);
            }
        }
    }

    if (entry.fingerprint.empty())
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "Failed to calculate key footprint");

    return EC_Normal;
}

}

}
}