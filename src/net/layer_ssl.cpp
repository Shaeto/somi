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
