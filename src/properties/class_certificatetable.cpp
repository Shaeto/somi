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

#include <somi/properties/classes/certificatetable.h>
#include <somi/properties/error.h>
#include <somi/crypto/digest.h>
#include <somi/error.h>
#include <somi/properties/certificateentry.h>
#include <somi/properties/index.h>
#include <somi/properties/table.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/bio.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>
#include <dcmtk/ofstd/ofcond.h>
#include <openssl/asn1.h>
#include <openssl/bn.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/obj_mac.h>
#include <openssl/objects.h>
#include <openssl/types.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sstream>
#include <cctype>
#include <ctime>
#include <functional>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace somi
{

namespace props
{

namespace Classes
{

OFCondition CertificateTable::create(entry_type& entry) const
{
    OFCondition cond = Table<CertificateEntry, NumericIndex>::create(entry);
    if (cond.bad())
        return cond;

    if (entry.fingerprint.empty())
    {
        cond = read_certificate_properties(entry);
        if (cond.bad())
            return cond;

        if (!entry.privkeyuri.empty())
        {
            cond = process_key_properties(entry);
            if (cond.bad())
                return cond;
            entry.hasprivkey = true;
        }
        else
        {
            entry.hasprivkey = false;
            entry.privkeyalg.clear();
            entry.privkeysize = 0;
        }
    }

    return EC_Normal;
}

static OFCondition convertOpenSSLError(unsigned long errorCode)
{
    if (errorCode == 0)
        return EC_Normal;

    const char* err = ERR_reason_error_string(errorCode);
    if (err == NULL)
        err = "OpenSSL error";

    // we generate special error codes for SSL errors
    if (ERR_LIB_SSL == ERR_GET_LIB(errorCode))
    {
        std::string c = "TLS error: ";
        c += err;

        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, c.c_str());
    }

    return makeOFCondition(OFM_somiprops,
        EPropCond_InvalidValue,
        OF_error,
        (std::string(err) + " (error code: " + std::to_string(errorCode) + ")").c_str());
}

static OFCondition read_certificate(std::istream& stream, X509*& x)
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

    x = PEM_read_bio_X509(mem_bio, nullptr, 0, nullptr);
    BIO_free_all(mem_bio);

    if (x == nullptr)
        return convertOpenSSLError(ERR_get_error());

    return EC_Normal;
}

static std::vector<std::pair<std::string, std::string>> _X509_NAME_to_vector(X509_NAME* name)
{
    std::vector<std::pair<std::string, std::string>> result;

    if (name == nullptr)
        return result;

    int count = X509_NAME_entry_count(name);
    for (int i = 0; i < count; i++)
    {
        X509_NAME_ENTRY* e = X509_NAME_get_entry(name, i);
        if (!e)
            continue;
        ASN1_OBJECT* k_obj = X509_NAME_ENTRY_get_object(e);
        if (!k_obj)
            continue;

        const char* k_sn = OBJ_nid2sn(OBJ_obj2nid(k_obj));
        if (k_sn)
        {
            ASN1_STRING* k_data = X509_NAME_ENTRY_get_data(e);
            if (k_data)
            {
                unsigned char* stmp = nullptr;
                ASN1_STRING_to_UTF8(&stmp, k_data);
                if (stmp)
                {
                    result.emplace_back(k_sn, reinterpret_cast<const char*>(stmp));
                    OPENSSL_free(stmp);
                }
            }
        }
    }
    return result;
}

[[maybe_unused]] static std::string _ASN1_TIME_to_ISO(const ASN1_TIME* t)
{
    if (t == nullptr)
        return "";

    struct tm tm_time;
    if (ASN1_TIME_to_tm(t, &tm_time) == 0)
        return "";

    char iso_string[256];
    if (strftime(iso_string, sizeof(iso_string), "%Y-%m-%dT%H:%M:%SZ", &tm_time) == 0)
    {
        return "";
    }

    return iso_string;
}

static std::time_t _ASN1_TIME_to_UTC(const ASN1_TIME* t)
{
    if (t == nullptr)
        return 0;

    struct tm tm_time;
    if (ASN1_TIME_to_tm(t, &tm_time) == 0)
        return 0;

    return mktime(&tm_time);
}

static std::string _BN_to_hex(BIGNUM* bn)
{
    std::string r;

    if (bn == nullptr)
        return r;

    auto hex_str = BN_bn2hex(bn);
    if (hex_str)
    {
        size_t len = strlen(hex_str);
        r.reserve(len + (len >> 1));
        for (size_t i = 0; i < len; i++)
        {
            if (i && !(i % 2))
                r += ':';
            r += static_cast<char>(std::tolower(static_cast<unsigned char>(hex_str[i])));
        }
        OPENSSL_free(hex_str);
    }
    return r;
}

static std::vector<std::string> parseSubjectAlternativeNames(X509* cert)
{
    std::vector<std::string> result;

    if (cert == nullptr)
        return result;

    GENERAL_NAMES* sans = reinterpret_cast<GENERAL_NAMES*>(X509_get_ext_d2i(cert, NID_subject_alt_name, NULL, NULL));

    if (sans)
    {
        int num_sans = sk_GENERAL_NAME_num(sans);
        for (int i = 0; i < num_sans; ++i)
        {
            GENERAL_NAME* gen = sk_GENERAL_NAME_value(sans, i);
            if (gen)
            {
                std::string san_value;
                switch (gen->type)
                {
                    case GEN_EMAIL:
                        san_value
                            = reinterpret_cast<char*>(const_cast<unsigned char*>(ASN1_STRING_get0_data(gen->d.rfc822Name)));
                        if (san_value.length())
                            result.push_back("email:" + san_value);
                        break;
                    case GEN_DNS:
                        san_value = reinterpret_cast<char*>(const_cast<unsigned char*>(ASN1_STRING_get0_data(gen->d.dNSName)));
                        if (san_value.length())
                            result.push_back("DNS:" + san_value);
                        break;
                    case GEN_IPADD:
                    {
                        int ip_len = gen->d.iPAddress->length;
                        if (ip_len == 4)
                        {  // IPv4
                            const unsigned char* ip_addr = gen->d.iPAddress->data;
                            san_value += std::to_string(static_cast<int>(ip_addr[0])) + "."
                                + std::to_string(static_cast<int>(ip_addr[1])) + "."
                                + std::to_string(static_cast<int>(ip_addr[2])) + "."
                                + std::to_string(static_cast<int>(ip_addr[3]));
                        }
                        else if (ip_len == 16)
                        {  // IPv6
                           // Handle IPv6 formatting
                        }
                        if (san_value.length())
                            result.push_back("IP:" + san_value);
                        break;
                    }
                    case GEN_URI:
                        san_value = reinterpret_cast<char*>(
                            const_cast<unsigned char*>(ASN1_STRING_get0_data(gen->d.uniformResourceIdentifier)));
                        if (san_value.length())
                            result.push_back("URI:" + san_value);
                        break;
                    default:
                        break;
                }
            }
        }
        GENERAL_NAMES_free(sans);
    }
    return result;
}

static inline size_t x509_fingerprint_size()
{
    auto size = EVP_MD_size(EVP_sha256());
    if (size <= 0)
        return 0;
    return static_cast<size_t>(size);
}

static inline std::vector<unsigned char> x509_get_fingerprint(const ::X509* cert)
{
    std::vector<unsigned char> fingerprint;
    fingerprint.resize(x509_fingerprint_size());

    if (::X509_digest(cert, EVP_sha256(), fingerprint.data(), NULL) != 1)
        return {};

    return fingerprint;
}

static inline std::vector<unsigned char> x509_get_pubkey_fingerprint(const ::X509* cert)
{
    auto pubkey = X509_get0_pubkey(cert);
    if (!pubkey)
        return {};

    unsigned char* pubkey_der = nullptr;
    int pubkey_der_len;
    pubkey_der_len = i2d_PUBKEY(pubkey, &pubkey_der);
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

OFCondition CertificateTable::read_certificate_properties(entry_type& entry) const
{
    X509* x = nullptr;

    std::istringstream iss(entry.uri);
    OFCondition cond = read_certificate(iss, x);
    if (cond.bad())
        return cond;

    std::unique_ptr<X509, std::function<void(X509*)>> cert{ x,
        [](X509* x_)
        {
            X509_free(x_);
        } };

    entry.version = static_cast<int>(X509_get_version(cert.get())) + 1;

    const ASN1_TIME* notBefore = X509_get0_notBefore(cert.get());
    entry.issued = _ASN1_TIME_to_UTC(notBefore);
    if (!entry.issued)
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "Incorrect certificate issue date");

    const ASN1_TIME* notAfter = X509_get0_notAfter(cert.get());
    entry.expires = _ASN1_TIME_to_UTC(notAfter);
    if (!entry.expires)
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "Incorrect certificate expiration date");

    auto v_subject = _X509_NAME_to_vector(X509_get_subject_name(cert.get()));
    for (const auto& s : v_subject)
    {
        if (entry.subject.length())
            entry.subject += "/";
        entry.subject += s.first + "=" + s.second;
    }

    auto v_issuer = _X509_NAME_to_vector(X509_get_issuer_name(cert.get()));
    for (const auto& s : v_issuer)
    {
        if (entry.issuer.length())
            entry.issuer += "/";
        entry.issuer += s.first + "=" + s.second;
    }

    auto asn_serial = X509_get_serialNumber(cert.get());
    if (asn_serial)
    {
        auto bn = ASN1_INTEGER_to_BN(asn_serial, NULL);
        if (bn)
        {
            entry.serial = _BN_to_hex(bn);
            BN_free(bn);
        }
    }

    {
        int mdnid, pknid, secbits;
        uint32_t flags;

        if (X509_get_signature_info(cert.get(), &mdnid, &pknid, &secbits, &flags))
        {
            auto signalg = OBJ_nid2sn(mdnid);
            if (signalg)
            {
                entry.signalg = signalg;
            }
            auto signkeyalg = OBJ_nid2sn(pknid);
            if (signkeyalg)
            {
                entry.signkeyalg = signkeyalg;
            }
            entry.signkeysize = static_cast<unsigned int>(secbits);
        }

        auto signalg = OBJ_nid2sn(X509_get_signature_nid(cert.get()));
        if (signalg)
        {
            entry.signalg = signalg;
        }
    }

    {
        EVP_PKEY* pub_key = X509_get0_pubkey(cert.get());

        if (pub_key)
        {
            auto pknid = EVP_PKEY_get_id(pub_key);
            if (pknid > 0 && pknid != NID_undef)
            {
                auto pubkeyalg = OBJ_nid2sn(pknid);
                if (pubkeyalg)
                {
                    entry.pubkeyalg = pubkeyalg;
                }
            }
            entry.pubkeysize = static_cast<unsigned int>(EVP_PKEY_get_bits(pub_key));
        }
    }

    {
        int ext_count = X509_get_ext_count(cert.get());
        for (int i = 0; i < ext_count; i++)
        {
            auto e = X509_get_ext(cert.get(), i);
            if (e)
            {
                auto o = X509_EXTENSION_get_object(e);
                if (o)
                {
                    char buf[1024];
                    int buf_len = sizeof(buf) - 1;

                    auto len = OBJ_obj2txt(buf, buf_len, o, 0);
                    if (len > 0)
                    {
                        std::string name(buf, static_cast<size_t>(len));
                        if (X509_EXTENSION_get_critical(e))
                        {
                            entry.x509v3extensions[name].insert("critical");
                        }

                        BIO* out = BIO_new(BIO_s_mem());
                        if (out)
                        {
                            X509V3_EXT_print(out, e, 0, 0);
                            len = BIO_read(out, buf, buf_len);
                            if (len > 0)
                            {
                                std::string value(buf, static_cast<size_t>(len));
                                entry.x509v3extensions[name].insert(value);
                                auto nid = OBJ_obj2nid(o);
                                if (nid == NID_subject_key_identifier)
                                {
                                    entry.skid = value;
                                }
                                else if (nid == NID_authority_key_identifier)
                                {
                                    entry.akid = value;
                                }
                            }
                            BIO_free(out);
                        }
                    }
                }
            }
        }
    }

    entry.san = parseSubjectAlternativeNames(cert.get());

    {
        auto fpv = x509_get_fingerprint(cert.get());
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

    {
        auto fpv = x509_get_pubkey_fingerprint(cert.get());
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

    if (entry.fingerprint.empty())
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "Failed to calculate certificate footprint");

    if (entry.pubkeyfingerprint.empty())
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "Failed to calculate public key footprint");

    if (entry.skid.empty())
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "Incorrect certificate subject key identifier");

    return EC_Normal;
}

static OFCondition process_private_key(std::string& strkey, std::string password, EVP_PKEY*& pkey)
{
    if (strkey.empty())
        return EC_IllegalParameter;

    BIO* mem_bio = BIO_new(BIO_s_mem());
    if (!mem_bio)
        return EC_MemoryExhausted;

    if (static_cast<size_t>(BIO_write(mem_bio, strkey.data(), static_cast<int>(strkey.length()))) != strkey.length())
    {
        BIO_free(mem_bio);
        return EC_MemoryExhausted;
    }

    pkey = PEM_read_bio_PrivateKey(mem_bio, nullptr, 0, password.length() ? const_cast<char*>(password.c_str()) : nullptr);

    OFCondition cond = pkey == nullptr ? convertOpenSSLError(ERR_get_error()) : EC_Normal;

    BIO_free(mem_bio);

    if (password.length())
    {
        // восстанавливаем ключ в виде PEM без использования пароля
        mem_bio = BIO_new(BIO_s_mem());
        if (PEM_write_bio_PrivateKey(mem_bio, pkey, NULL, NULL, 0, NULL, NULL) > 0)
        {
            size_t pending_bytes = BIO_ctrl_pending(mem_bio);
            if (pending_bytes)
            {
                char* read_buffer = static_cast<char*>(malloc(pending_bytes + 1));
                if (read_buffer)
                {
                    auto bytes_read = BIO_read(mem_bio, read_buffer, static_cast<int>(pending_bytes));
                    if (bytes_read == static_cast<int>(pending_bytes))
                    {
                        strkey.assign(read_buffer, static_cast<size_t>(bytes_read));
                    }
                    else
                        cond = convertOpenSSLError(ERR_get_error());
                    free(read_buffer);
                }
                else
                    cond = EC_MemoryExhausted;
            }
            else
                cond = EC_IllegalParameter;
        }
        else
            cond = convertOpenSSLError(ERR_get_error());
        BIO_free(mem_bio);
    }

    return cond;
}

[[maybe_unused]] static inline std::vector<unsigned char> PKEY_get_fingerprint(const ::EVP_PKEY* key)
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

OFCondition CertificateTable::process_key_properties(entry_type& entry) const
{
    EVP_PKEY* pk = nullptr;

    OFCondition cond = process_private_key(entry.privkeyuri, entry.privkeypsw, pk);
    if (cond.bad())
        return makeOFCondition(OFM_somiprops,
            EPropCond_InvalidValue,
            OF_error,
            (std::string("Failed to open private key: ") + cond.text() + " " + entry.privkeypsw).c_str());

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
                entry.privkeyalg = keyalg;
            }
        }
        entry.privkeysize = static_cast<unsigned int>(EVP_PKEY_get_bits(key.get()));
    }

    {
        std::string pubkeyfingerprint;
        auto fpv = PKEY_get_pubkey_fingerprint(key.get());
        if (fpv.size())
        {
            pubkeyfingerprint.reserve(3 * fpv.size() + 16);
            pubkeyfingerprint = "SHA256";
            for (auto b : fpv)
            {
                if (pubkeyfingerprint.length())
                    pubkeyfingerprint += ':';
                pubkeyfingerprint += uint8_to_hex(b);
            }
        }

        if (entry.pubkeyfingerprint != pubkeyfingerprint)
            return makeOFCondition(
                OFM_somiprops, EPropCond_InvalidValue, OF_error, "The private key does not match the certificate");
    }

    return EC_Normal;
}

}

}
}