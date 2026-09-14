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