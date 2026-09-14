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

#include <somi/net/ssl/layer.h>
#include <somi/crypto/x509.h>
#include <dcmtk/dcmtls/tlscond.h>
#include <dcmtk/ofstd/ofcond.h>
#include <openssl/obj_mac.h>
#include <openssl/types.h>
#include <somi/crypto/evp.h>
#include <somi/net/profile.h>
#include <mutex>
#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_set>
#include <vector>

namespace somi
{

namespace net
{

OFCondition LayerSSL::configure(TLSConnectionProfile& profile)
{
    OFCondition cond = setTLSProfile(profile.tlsprofile);
    if (cond.bad())
        return cond;

    if (profile.dhparams.get() != nullptr)
    {
        if (!setTempDHParameters0(profile.dhparams->getNativeHandle()))
            return EC_IllegalParameter;
        // класс DCMTK / OpenSSL забирают права на DH Params
        profile.dhparams->detachNativeHandle();
        profile.dhparams.reset();
    }

    for (const auto& c : profile.additionalCipherSuites)
    {
        cond = addCipherSuite(c.c_str());
        if (cond.bad())
            return cond;
    }
    cond = activateCipherSuites();
    if (cond.bad())
        return cond;

    setCertificateVerification(profile.verification);

    if (profile.certificate.get() != nullptr)
    {
        cond = setCertificate(profile.certificate->getNativeHandle(), profile.tlsprofile);
        if (cond.bad())
            return cond;
    }
    if (profile.privatekey.get() != nullptr)
    {
        cond = setPrivateKey(profile.privatekey->getNativeHandle());
        if (cond.bad())
            return cond;
        if (!checkPrivateKeyMatchesCertificate())
            return EC_IllegalParameter;
    }

    for (const auto& cert : profile.trustedCertificates)
    {
        if (cert.get() == nullptr)
            return EC_IllegalParameter;

        cond = addTrustedCertificate(cert->getNativeHandle());
        if (cond.bad())
            return cond;
    }

    for (const auto& cert : profile.authenticatedCertificates)
    {
        if (cert.get() == nullptr)
            return EC_IllegalParameter;

        std::string skid = cert->skid();

        if (skid.empty())
            return DCMTLS_EC_X509VerifyMissingSubjectKeyIdentifier;

        addPeerAuthenticationCertificate(skid);
    }

    return EC_Normal;
}

OFCondition LayerSSL::authenticatePeerCertificate(const X509* certificate, [[maybe_unused]] const X509_STORE_CTX* storeContext)
{
    std::shared_lock lock(m_layer_mutex);

    somi::crypto::x509::Certificate cert(const_cast<X509*>(certificate));
    std::unique_ptr<somi::crypto::x509::Extension> ext = cert.getExtension(NID_subject_key_identifier);

    if (!ext || ext->value.empty())
        return DCMTLS_EC_X509VerifyMissingSubjectKeyIdentifier;

    if (m_authenticated_certificates.find(ext->value) == m_authenticated_certificates.end())
        return DCMTLS_EC_X509VerifyCertRejected;

    return EC_Normal;
}

void LayerSSL::addPeerAuthenticationCertificate(const std::string& skid)
{
    std::unique_lock lock(m_layer_mutex);
    m_authenticated_certificates.insert(skid);
}

}
}
