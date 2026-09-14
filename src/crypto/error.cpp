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

#include <somi/error.h>
#include <somi/crypto/error.h>
#include <openssl/err.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <sstream>
#include <iomanip>
#include <memory>

// implementation of specializable error codes

SomiCryptoECUnknownCiphersuiteConst::SomiCryptoECUnknownCiphersuiteConst()
{
    theModule = OFM_somicrypto;
    theCode = 3;
    theStatus = OF_error;
    theText = "Unknown or invalid ciphersuite";
}

OFCondition SomiCryptoECUnknownCiphersuiteConst::operator()(const char* ciphersuiteName) const
{
    if (!ciphersuiteName)
        return *this;
    std::stringstream os;
    os << theText << ": " << ciphersuiteName;
    return makeOFCondition(theModule, theCode, theStatus, os.str().c_str());
}

SomiCryptoECFailedToLoadPrivateKeyConst::SomiCryptoECFailedToLoadPrivateKeyConst()
{
    theModule = OFM_somicrypto;
    theCode = 5;
    theStatus = OF_error;
    theText = "Unable to load private TLS key";
}

OFCondition SomiCryptoECFailedToLoadPrivateKeyConst::operator()(const char* privateKeyFile) const
{
    if (!privateKeyFile)
        return *this;
    std::stringstream os;
    os << theText << " from '" << privateKeyFile << '\'';
    return makeOFCondition(theModule, theCode, theStatus, os.str().c_str());
}

SomiCryptoECFailedToLoadCertificateConst::SomiCryptoECFailedToLoadCertificateConst()
{
    theModule = OFM_somicrypto;
    theCode = 6;
    theStatus = OF_error;
    theText = "Unable to load certificate";
}

OFCondition SomiCryptoECFailedToLoadCertificateConst::operator()(const char* certificateFile) const
{
    if (!certificateFile)
        return *this;
    std::stringstream os;
    os << theText << " from '" << certificateFile << '\'';
    return makeOFCondition(theModule, theCode, theStatus, os.str().c_str());
}

SomiCryptoECMismatchedPrivateKeyAndCertificateConst::SomiCryptoECMismatchedPrivateKeyAndCertificateConst()
{
    theModule = OFM_somicrypto;
    theCode = 7;
    theStatus = OF_error;
    theText = "Private key and certificate do not match";
}

OFCondition SomiCryptoECMismatchedPrivateKeyAndCertificateConst::operator()(
    const char* privateKeyFile, const char* certificateFile) const
{
    if (!privateKeyFile || !certificateFile)
        return *this;
    std::stringstream os;
    os << "Private key '" << privateKeyFile << "' and certificate '" << certificateFile << "' do not match";
    return makeOFCondition(theModule, theCode, theStatus, os.str().c_str());
}

SomiCryptoECGenericOpenSSLError::SomiCryptoECGenericOpenSSLError()
{
    theModule = OFM_somicrypto;
    theCode = 8;
    theStatus = OF_error;
    theText = "OpenSSL error";
}

OFCondition SomiCryptoECGenericOpenSSLError::operator()(unsigned long errorCode) const
{
    const char* ls = ERR_lib_error_string(errorCode);
    if (ls == NULL)
        ls = "unknown library";

    const char* rs = ERR_reason_error_string(errorCode);
    if (rs == NULL)
        rs = "unknown error";

    std::stringstream os;
    os << theText << " " << std::hex << std::setfill('0') << std::setw(8) << errorCode << ": " << ls
       << ": " << rs;

    return makeOFCondition(theModule, theCode, theStatus, os.str().c_str());
}

// instantiation of specializable error codes
const SomiCryptoECUnknownCiphersuiteConst SOMI_CRYPTO_EC_UnknownCiphersuite;
const SomiCryptoECFailedToLoadPrivateKeyConst SOMI_CRYPTO_EC_FailedToLoadPrivateKey;
const SomiCryptoECFailedToLoadCertificateConst SOMI_CRYPTO_EC_FailedToLoadCertificate;
const SomiCryptoECMismatchedPrivateKeyAndCertificateConst SOMI_CRYPTO_EC_MismatchedPrivateKeyAndCertificate;
const SomiCryptoECGenericOpenSSLError SOMI_CRYPTO_EC_GenericOpenSSLError;
