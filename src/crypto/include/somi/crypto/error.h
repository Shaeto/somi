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

#ifndef NSSOMI_CRYPTO_ERROR_H
#define NSSOMI_CRYPTO_ERROR_H

#include <dcmtk/ofstd/ofcond.h>

/** A struct for creating an unknown ciphersuite error condition.
 */
struct SomiCryptoECUnknownCiphersuiteConst : OFConditionConst
{
    /** Constructor, initializes the OFConditionConst base.
     *  Don't use this if you don't have a very good reason.
     */
    SomiCryptoECUnknownCiphersuiteConst();

    /** Create a specialized unknown ciphersuite error condition that
     *  refers to the name of the unknown ciphersuite that was used.
     *  @param ciphersuiteName the name of the unknown ciphersuite.
     *  @return an OFCondition that compares equal to
     *    DCMTLS_EC_UnknownCiphersuite but also refers to the name of the
     *    ciphersuite in its descriptive text.
     */
    OFCondition operator()(const char* ciphersuiteName) const;
};

/** A struct for creating a failed to load private key error condition.
 */
struct SomiCryptoECFailedToLoadPrivateKeyConst : OFConditionConst
{
    /** Constructor, initializes the OFConditionConst base.
     *  Don't use this if you don't have a very good reason.
     */
    SomiCryptoECFailedToLoadPrivateKeyConst();

    /** Create a specialized failed to load private key error condition that
     *  refers to the file name of the private key that failed to load.
     *  @param privateKeyFile the file name of the private key file.
     *  @return an OFCondition that compares equal to
     *    DCMTLS_EC_FailedToLoadPrivateKey but also refers to the file name of
     *    the private key in its descriptive text.
     */
    OFCondition operator()(const char* privateKeyFile) const;
};

/** A struct for creating a failed to load certificate error condition.
 */
struct SomiCryptoECFailedToLoadCertificateConst : OFConditionConst
{
    /** Constructor, initializes the OFConditionConst base.
     *  Don't use this if you don't have a very good reason.
     */
    SomiCryptoECFailedToLoadCertificateConst();

    /** Create a specialized failed to load certificate error condition that
     *  refers to the file name of the certificate that failed to load.
     *  @param certificateFile the file name of the certificate file.
     *  @return an OFCondition that compares equal to
     *    DCMTLS_EC_FailedToLoadCertificate but also refers to the file name of
     *    the certificate in its descriptive text.
     */
    OFCondition operator()(const char* certificateFile) const;
};

/** A struct for creating a mismatched private key and certificate error condition.
 */
struct SomiCryptoECMismatchedPrivateKeyAndCertificateConst : OFConditionConst
{
    /** Constructor, initializes the OFConditionConst base.
     *  Don't use this if you don't have a very good reason.
     */
    SomiCryptoECMismatchedPrivateKeyAndCertificateConst();

    /** Create a specialized mismatched private key and certificate error condition
     *  that refers to the file names of the private key and certificate file that
     *  did not match.
     *  @param privateKeyFile the file name of the private key file.
     *  @param certificateFile the file name of the certificate file.
     *  @return an OFCondition that compares equal to
     *    DCMTLS_EC_MismatchedPrivateKeyAndCertificate but also refers to the file
     *    names of the private key and certificate in its descriptive text.
     */
    OFCondition operator()(const char* privateKeyFile, const char* certificateFile) const;
};

/** A struct for creating an error condition related to a generic OpenSSL error
 */
struct SomiCryptoECGenericOpenSSLError : OFConditionConst
{
    /** Constructor, initializes the OFConditionConst base.
     *  Don't use this if you don't have a very good reason.
     */
    SomiCryptoECGenericOpenSSLError();

    /** Create a specialized OpenSSL error condition
     *  that refers to the OpenSSL error code.
     *  @param errorCode OpenSSL error code
     *  @return an OFCondition that compares equal to
     *    DCMTLS_EC_GenericOpenSSLError but also refers to
     *    the OpenSSL error code, library and reason in its descriptive text.
     */
    OFCondition operator()(unsigned long errorCode) const;
};

// Declaration of generic error code instances

/// condition constant: TLS ciphersuite not supported
extern const SomiCryptoECUnknownCiphersuiteConst SOMI_CRYPTO_EC_UnknownCiphersuite;

/// condition constant: loading of the private key failed
extern const SomiCryptoECFailedToLoadPrivateKeyConst SOMI_CRYPTO_EC_FailedToLoadPrivateKey;

/// condition constant: loading of the certificate failed
extern const SomiCryptoECFailedToLoadCertificateConst SOMI_CRYPTO_EC_FailedToLoadCertificate;

/// condition constant: mismatch between private key and certificate
extern const SomiCryptoECMismatchedPrivateKeyAndCertificateConst SOMI_CRYPTO_EC_MismatchedPrivateKeyAndCertificate;

/// condition constant: OpenSSL error
extern const SomiCryptoECGenericOpenSSLError SOMI_CRYPTO_EC_GenericOpenSSLError;

#endif