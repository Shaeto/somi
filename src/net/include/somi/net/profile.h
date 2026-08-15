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

#ifndef NSSOMI_NETWORK_CONNECTION_PROFILE_H
#define NSSOMI_NETWORK_CONNECTION_PROFILE_H

#include <dcmtk/dcmtls/tlslayer.h>

#include <somi/crypto/x509.h>
#include <somi/crypto/evp.h>

#include <memory>
#include <vector>

namespace somi
{

namespace net
{

// структура описывающая профиль безопасности TLS соединения
struct TLSConnectionProfile
{
    TLSConnectionProfile()
    : tlsprofile(TSP_Profile_None)
    , additionalCipherSuites{ "ECDHE-ECDSA-AES128-GCM-SHA256",
        "ECDHE-RSA-AES128-GCM-SHA256",
        "ECDHE-ECDSA-AES256-GCM-SHA384",
        "ECDHE-RSA-AES256-GCM-SHA384",
        "ECDHE-ECDSA-CHACHA20-POLY1305",
        "ECDHE-RSA-CHACHA20-POLY1305" }
    , verification(DCV_requireCertificate)
    {
    }

    TLSConnectionProfile(DcmTLSSecurityProfile p, DcmCertificateVerification v) : tlsprofile(p), verification(v)
    {
    }

    // TLS профиль, определяющий базовый список разрешённых протоколов и алгоритмов
    DcmTLSSecurityProfile tlsprofile;

    // список дополнительных (относительно tlsprofile) алгоритмов
    std::vector<std::string> additionalCipherSuites;

    // параметры Diffie-Hellman (DH)
    std::shared_ptr<somi::crypto::evp::DHParams> dhparams;

    // тип проверки доверия сертификату удалённого узла
    DcmCertificateVerification verification;

    // сертификат идентифицирующий данный узел при подключении
    std::shared_ptr<somi::crypto::x509::Certificate> certificate;

    // криптографический ключ используемый в данном соединении
    std::shared_ptr<somi::crypto::evp::PKey> privatekey;

    // цепочки доверенных сертификатов для процесса проверки сертификата удалённого узла
    std::vector<std::shared_ptr<somi::crypto::x509::Certificate>> trustedCertificates;

    // список авторизованных сертификатов
    std::vector<std::shared_ptr<somi::crypto::x509::Certificate>> authenticatedCertificates;

    // опциональный список доверенных сертификатов который отправляется клиенту
    // для принятия решения о выборе сертификата
    // cppcheck-suppress unusedStructMember
    std::vector<std::shared_ptr<somi::crypto::x509::Certificate>> clientTrustedCertificates;
};

}
}
#endif  /// NSSOMI_NETWORK_CONNECTION_PROFILE_H