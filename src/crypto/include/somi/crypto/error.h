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