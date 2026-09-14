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

#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmtls/tlsciphr.h>

#include <vector>
#include <algorithm>

// утилита генерации описания шифров для библиотеки SOMI::Const::Cipher

std::ostream& operator<<(std::ostream& os, const DcmTLSSecurityProfile& v)
{
    switch (v)
    {
        case TSP_Profile_None:
            std::cout << "NONE";
            break;
        case TSP_Profile_Basic:
            std::cout << "BASIC";
            break;
        case TSP_Profile_AES:
            std::cout << "AES";
            break;
        case TSP_Profile_BCP195:
            std::cout << "BCP-195";
            break;
        case TSP_Profile_BCP195_ND:
            std::cout << "BCP-195-ND";
            break;
        case TSP_Profile_BCP195_Extended:
            std::cout << "BCP-195-EXT";
            break;
        case TSP_Profile_BCP_195_RFC_8996:
            std::cout << "BCP-195-RFC-8996";
            break;
        case TSP_Profile_BCP_195_RFC_8996_Modified:
            std::cout << "BCP-195-RFC-8996-MOD";
            break;
        case TSP_Profile_IHE_ATNA_Unencrypted:
            std::cout << "IHE-ATNA-UNENCRYPTED";
            break;
    }

    return os;
}

std::ostream& operator<<(std::ostream& os, const DcmTLSCipherProtocolVersion& v)
{
    switch (v)
    {
        case TPV_SSLv3:
            os << "SSL 3";
            break;
        case TPV_TLSv12:
            os << "TLS 1.2";
            break;
        case TPV_TLSv13:
            os << "TLS 1.3";
            break;
    }

    return os;
}

std::ostream& operator<<(std::ostream& os, const DcmTLSCipherKeyExchange& v)
{
    switch (v)
    {
        case TKE_RSA:
            os << "RSA";
            break;
        case TKE_ECDH:
            os << "ECDH";
            break;
        case TKE_ECDH_ECDSA:
            os << "ECDH_ECDSA";
            break;
        case TKE_ECDH_RSA:
            os << "ECDH_RSA";
            break;
        case TKE_DH:
            os << "DH";
            break;
        case TKE_TLSv13:
            os << "TLS 1.3";
            break;
        case TKE_TLSv13_GOST:
            os << "TLS 1.3 GOST";
            break;
    }

    return os;
}

std::ostream& operator<<(std::ostream& os, const DcmTLSCipherAuthentication& v)
{
    switch (v)
    {
        case TCA_DSS:
            os << "DSS";
            break;
        case TCA_ECDH:
            os << "ECDH";
            break;
        case TCA_ECDSA:
            os << "ECDSA";
            break;
        case TCA_RSA:
            os << "RSA";
            break;
        case TCA_TLSv13:
            os << "TLS 1.3";
            break;
        case TCA_GOSTR341112:
            os << "GOST R 34.11-2012";
            break;
        case TCA_TLSv13_GOST:
            os << "TLS 1.3 GOST";
            break;
    }

    return os;
}

std::ostream& operator<<(std::ostream& os, const DcmTLSCipherEncryption& v)
{
    switch (v)
    {
        case TCE_None:
            os << "None";
            break;
        case TCE_3DES:
            os << "3DES";
            break;
        case TCE_AES:
            os << "AES";
            break;
        case TCE_AESGCM:
            os << "AESGCM";
            break;
        case TCE_Camellia:
            os << "Camellia";
            break;
        case TCE_ChaCha20:
            os << "ChaCha20";
            break;
        case TCE_GOST28147:
            os << "GOST 28147-89";
            break;
        case TCE_Kuznyechik:
            os << "Kuznyechik";
            break;
        case TCE_Magma:
            os << "Magma";
            break;
    }

    return os;
}


std::ostream& operator<<(std::ostream& os, const DcmTLSCipherMAC& v)
{
    switch (v)
    {
        case TCM_SHA1:
            os << "SHA1";
            break;
        case TCM_SHA256:
            os << "SHA256";
            break;
        case TCM_SHA384:
            os << "SHA384";
            break;
        case TCM_AEAD:
            os << "AEAD";
            break;
        case TCM_CBC_MAC:
            os << "MAC";
            break;
        case TCM_GOST_MAC:
            os << "GOST-MAC";
            break;
        case TCM_GOSTR341112:
            os << "GOSTR341112";
            break;
    }

    return os;
}

std::ostream& operator<<(std::ostream& os, const DcmTLSCipherMode& v)
{
    switch (v)
    {
        case TKM_NA:
            os << "NA";
            break;
        case TKM_CBC:
            os << "CBC";
            break;
        case TKM_GCM:
            os << "GCM";
            break;
        case TKM_CCM:
            os << "CCM";
            break;
        case TKM_CNT_IMIT:
            os << "CNT_IMIT";
            break;
        case TKM_CTR_ACPKM:
            os << "CTR_ACPKM";
            break;
        case TKM_MGM:
            os << "MGM";
            break;
    }

    return os;
}

bool isCipherSuiteAllowed(DcmTLSCiphersuiteHandler& handler, DcmTLSSecurityProfile profile, size_t idx)
{
    size_t keySize = 0;
    size_t effectiveSize = 0;
    std::string suiteName;
    switch (profile)
    {
        case TSP_Profile_Basic:
        case TSP_Profile_AES:
        case TSP_Profile_BCP195:
        case TSP_Profile_BCP195_ND:
            // make sure that we don't add a NULL ciphersuite (i.e. a ciphersuite
            // without encryption) to one of the secure TLS profiles, because this
            // would jeopardize communication security. NULL ciphersuites are only
            // permitted in the "IHE ATNA unencrypted" profile, or when no profile is used.
            keySize = handler.getCipherSuiteKeySize(idx);
            if (keySize == 0)
            {
                // DCMTLS_FATAL("Unencrypted ciphersuite '" << suite << "' not permitted with security profile '" <<
                // lookupProfileName(currentProfile) << "'");
                return false;
            }
            // static RSA should not be used
            if (TKE_RSA == handler.getCipherSuiteKeyExchange(idx))
            {
                // DCMTLS_WARN("Ciphersuite '" << suite << "' uses RSA key transport. RFC 7525 recommends that such cipher
                // suites should not be used.");
            }
            break;

        case TSP_Profile_BCP_195_RFC_8996:
            // make sure that we don't add a NULL ciphersuite (i.e. a ciphersuite without encryption)
            keySize = handler.getCipherSuiteKeySize(idx);
            if (keySize == 0)
            {
                // DCMTLS_FATAL("Unencrypted ciphersuite '" << suite << "' not permitted with security profile '" <<
                // lookupProfileName(currentProfile) << "'");
                return false;
            }
            // SHA-1 MUST NOT be used. This also applies to MD5, but we don't support any MD5 ciphersuites anyway
            if (TCM_SHA1 == handler.getCipherSuiteMAC(idx))
            {
                // DCMTLS_FATAL("Ciphersuite '" << suite << "' using SHA-1 MAC not permitted with security profile '" <<
                // lookupProfileName(currentProfile) << "'");
                return false;
            }
            // print a warning if the TLS_RSA_WITH_AES_128_CBC_SHA ciphersuite is added
            if (suiteName == "TLS_RSA_WITH_AES_128_CBC_SHA")
            {
                // DCMTLS_WARN("RFC 9325 recommends that ciphersuite 'TLS_RSA_WITH_AES_128_CBC_SHA' should not be used.");
            }
            else
            {
                // print a warning if a static RSA ciphersuite is added
                if (TKE_RSA == handler.getCipherSuiteKeyExchange(idx))
                {
                    // DCMTLS_WARN("Ciphersuite '" << suite << "' uses RSA key transport. RFC 9325 recommends that such cipher
                    // suites should not be used.");
                }
                // print a warning if a DHE ciphersuite is added
                if (TKE_DH == handler.getCipherSuiteKeyExchange(idx))
                {
                    // DCMTLS_WARN("Ciphersuite '" << suite << "' uses ephemeral finite-field Diffie-Hellman key agreement. RFC
                    // 9325 recommends that such cipher suites should not be used.");
                }
            }
            // print a warning if a block cipher in CBC mode is added
            if (TKM_CBC == handler.getCipherSuiteMode(idx))
            {
                // DCMTLS_WARN("Ciphersuite '" << suite << "' uses CBC mode of operation. RFC 9325 recommends that such cipher
                // suites should not be used, unless both sides support the encrypt_then_mac extension (we do).");
            }
            // print a warning if cipher with less than 128 bits of effective key length is added.
            // Actually this should never happen because 3DES is the only cipher suite with less than 128 bits supported in
            // DCMTK, and that one is already blocked by the test for SHA-1. Nevertheless, make sure we remain on the safe side.
            effectiveSize = handler.getCipherSuiteEffectiveKeySize(idx);
            if (effectiveSize < 128)
            {
                // DCMTLS_WARN("Ciphersuite '" << suite << "' only offers ' << effectiveSize << ' bits of effective key length.
                // RFC 9325 recommends that cipher suites offering less than 128 bits should not be used.");
            }
            break;

        case TSP_Profile_BCP195_Extended:
        case TSP_Profile_BCP_195_RFC_8996_Modified:
            // DCMTLS_FATAL("Additional ciphersuites not permitted with security profile '" << lookupProfileName(currentProfile)
            // << "'");
            return false;
            break;

        case TSP_Profile_None:
        case TSP_Profile_IHE_ATNA_Unencrypted:
            // do nothing
            break;
    }

    return true;
}

int main(void)
{
    std::vector<DcmTLSSecurityProfile> profiles = { TSP_Profile_None,
        TSP_Profile_Basic,
        TSP_Profile_AES,
        TSP_Profile_BCP195,
        TSP_Profile_BCP195_ND,
        TSP_Profile_BCP195_Extended,
        TSP_Profile_BCP_195_RFC_8996,
        TSP_Profile_BCP_195_RFC_8996_Modified,
        TSP_Profile_IHE_ATNA_Unencrypted };

    std::vector<std::pair<size_t, size_t>> cipher_order;

    DcmTLSCiphersuiteHandler handler;

    for (size_t i = 0; i < handler.getNumberOfCipherSuites(); i++)
    {
        size_t weight = 0;

        switch (handler.getCipherSuiteKeyExchange(i))
        {
            case TKE_RSA:
                weight += 1;
                break;
            case TKE_ECDH_RSA:
                weight += 2;
                break;
            case TKE_ECDH:
                weight += 3;
                break;
            case TKE_ECDH_ECDSA:
                weight += 4;
                break;
            case TKE_DH:
                weight += 5;
                break;
            case TKE_TLSv13:
                weight += 6;
                break;
            case TKE_TLSv13_GOST:
                weight += 7;
                break;
        }

        weight *= 1000000;
        weight += handler.getCipherSuiteEffectiveKeySize(i);
        weight *= 10;

        switch (handler.getCipherSuiteMAC(i))
        {
            case TCM_SHA1:
                weight += 1;
                break;
            case TCM_SHA256:
                weight += 2;
                break;
            case TCM_SHA384:
                weight += 3;
                break;
            case TCM_AEAD:
                weight += 4;
                break;
            case TCM_CBC_MAC:
                weight += 5;
                break;
            case TCM_GOST_MAC:
                weight += 6;
                break;
            case TCM_GOSTR341112:
                weight += 7;
                break;
        }
        cipher_order.emplace_back(i, weight);
    }

    for (size_t i = 0; i < handler.getNumberOfTLS13CipherSuites(); i++)
    {
        size_t weight = 0;

        switch (handler.getTLS13CipherSuiteKeyExchange(i))
        {
            case TKE_RSA:
                weight += 1;
                break;
            case TKE_ECDH_RSA:
                weight += 2;
                break;
            case TKE_ECDH:
                weight += 3;
                break;
            case TKE_ECDH_ECDSA:
                weight += 4;
                break;
            case TKE_DH:
                weight += 5;
                break;
            case TKE_TLSv13:
                weight += 6;
                break;
            case TKE_TLSv13_GOST:
                weight += 7;
                break;
        }

        weight *= 1000000;
        weight += handler.getTLS13CipherSuiteEffectiveKeySize(i);
        weight *= 10;

        switch (handler.getTLS13CipherSuiteMAC(i))
        {
            case TCM_SHA1:
                weight += 1;
                break;
            case TCM_SHA256:
                weight += 2;
                break;
            case TCM_SHA384:
                weight += 3;
                break;
            case TCM_AEAD:
                weight += 4;
                break;
            case TCM_CBC_MAC:
                weight += 5;
                break;
            case TCM_GOST_MAC:
                weight += 6;
                break;
            case TCM_GOSTR341112:
                weight += 7;
                break;
        }
        cipher_order.emplace_back(i, weight);
    }

    std::sort(cipher_order.begin(),
        cipher_order.end(),
        [](std::pair<size_t, size_t> a, std::pair<size_t, size_t> b)
        {
            return a.second < b.second;
        });

    std::cout << "our %Suites = (" << std::endl;

    for (size_t i = 0; i < handler.getNumberOfCipherSuites(); i++)
    {
        size_t order = 0;

        for (size_t j = 0; j < cipher_order.size(); j++)
        {
            if (cipher_order[j].first == i)
            {
                order = j * 10;
                break;
            }
        }

        if (i)
            std::cout << "," << std::endl;

        std::string iana_name = handler.getTLSCipherSuiteName(i);

        std::string openssl_name = handler.getOpenSSLCipherSuiteName(i);
        auto version = handler.getCipherSuiteProtocolVersion(i);
        auto ke = handler.getCipherSuiteKeyExchange(i);
        auto auth = handler.getCipherSuiteAuthentication(i);
        auto enc = handler.getCipherSuiteEncryption(i);
        auto mac = handler.getCipherSuiteMAC(i);
        auto mode = handler.getCipherSuiteMode(i);
        auto size = handler.getCipherSuiteKeySize(i);
        auto esize = handler.getCipherSuiteEffectiveKeySize(i);

        std::vector<DcmTLSSecurityProfile> disallowed_in;

        for (auto p : profiles)
        {
            if (!isCipherSuiteAllowed(handler, p, i))
            {
                disallowed_in.push_back(p);
            }
        }

        std::cout << "'" << iana_name << "' => {" << std::endl;
        if (disallowed_in.size())
        {
            std::cout << "compatibility => {" << std::endl;
            for (size_t pi = 0; pi < disallowed_in.size(); pi++)
            {
                if (pi)
                    std::cout << "," << std::endl;
                std::cout << "'" << disallowed_in[pi] << "' => 0";
            }
            std::cout << std::endl << "}," << std::endl;
        }
        std::cout << "openssl_name => " << "'" << openssl_name << "'," << std::endl;
        std::cout << "version => " << "'" << version << "'," << std::endl;
        std::cout << "key_exchange => " << "'" << ke << "'," << std::endl;
        std::cout << "authentication => " << "'" << auth << "'," << std::endl;
        std::cout << "encryption => " << "'" << enc << "'," << std::endl;
        std::cout << "mac => " << "'" << mac << "'," << std::endl;
        std::cout << "key_size => " << size << "," << std::endl;
        std::cout << "key_esize => " << esize << "," << std::endl;
        std::cout << "order => " << order << std::endl;
        std::cout << "}";
    }

    for (size_t i = 0; i < handler.getNumberOfTLS13CipherSuites(); i++)
    {
        size_t order = 0;

        for (size_t j = 0; j < cipher_order.size(); j++)
        {
            if (cipher_order[j].first == i)
            {
                order = j * 10;
                break;
            }
        }

        std::cout << "," << std::endl;

        std::string iana_name = handler.getTLS13CipherSuiteName(i);

        std::string openssl_name = handler.getOpenSSLTLS13CipherSuiteName(i);
        auto version = handler.getTLS13CipherSuiteProtocolVersion(i);
        auto ke = handler.getTLS13CipherSuiteKeyExchange(i);
        auto auth = handler.getTLS13CipherSuiteAuthentication(i);
        auto enc = handler.getTLS13CipherSuiteEncryption(i);
        auto mac = handler.getTLS13CipherSuiteMAC(i);
        auto mode = handler.getTLS13CipherSuiteMode(i);
        auto size = handler.getTLS13CipherSuiteKeySize(i);
        auto esize = handler.getTLS13CipherSuiteEffectiveKeySize(i);

        std::cout << "'" << iana_name << "' => {" << std::endl;
        std::cout << "openssl_name => " << "'" << openssl_name << "'," << std::endl;
        std::cout << "version => " << "'" << version << "'," << std::endl;
        std::cout << "key_exchange => " << "'" << ke << "'," << std::endl;
        std::cout << "authentication => " << "'" << auth << "'," << std::endl;
        std::cout << "encryption => " << "'" << enc << "'," << std::endl;
        std::cout << "mac => " << "'" << mac << "'," << std::endl;
        std::cout << "key_size => " << size << "," << std::endl;
        std::cout << "key_esize => " << esize << "," << std::endl;
        std::cout << "order => " << order << std::endl;
        std::cout << "}";
    }
    std::cout << std::endl << ");" << std::endl;

    std::cout << "our %Profiles = (" << std::endl;
    for (size_t i = 0; i < profiles.size(); i++)
    {
        if (i)
            std::cout << "," << std::endl;

        std::cout << "'" << profiles[i] << "' => {" << std::endl;

        std::string list;
        handler.setTLSProfile(profiles[i]);

        std::cout << "'TLSv13-ENABLED' => " << (handler.isTLS13Enabled() ? 1 : 0) << "," << std::endl;

        handler.getListOfCipherSuitesForOpenSSL(list, true);

        char* token = strtok(list.data(), ":");

        std::string list2;
        while (token != NULL)
        {
            size_t idx = handler.lookupCiphersuite(token);

            if (idx >= handler.getNumberOfCipherSuites())
            {
                idx = handler.lookupCiphersuiteByOpenSSLName(token);
                if (idx < handler.getNumberOfCipherSuites())
                {
                    const char* suite = handler.getTLSCipherSuiteName(idx);

                    if (suite)
                    {
                        if (list2.length())
                            list2 += ":";
                        list2 += suite;
                    }
                }
            }
            else
            {
                if (list2.length())
                    list2 += ":";
                list2 += token;
            }

            token = strtok(NULL, ":");
        }
        std::cout << "'OPENSSL-SSLv3-TLSv12' => '" << list2 << "'," << std::endl;

        handler.getListOfTLS13CipherSuitesForOpenSSL(list, true);

        if (list.length() == 0 && handler.isTLS13Enabled())
            list = "TLS_AES_256_GCM_SHA384:TLS_CHACHA20_POLY1305_SHA256:TLS_AES_128_GCM_SHA256";

        std::cout << "'OPENSSL-TLSv13' => '" << list << "'" << std::endl;


        std::cout << "}";
    }

    std::cout << std::endl << ");" << std::endl;

    return 0;
}
