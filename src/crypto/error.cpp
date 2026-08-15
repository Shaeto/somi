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
