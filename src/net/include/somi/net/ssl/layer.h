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

#ifndef NSSOMI_NETWORK_LAYER_SSL_H
#define NSSOMI_NETWORK_LAYER_SSL_H

#include <dcmtk/dcmtls/tlslayer.h>

#include <somi/net/profile.h>

#include <shared_mutex>
#include <unordered_set>

namespace somi
{

namespace net
{

class LayerSSL : public DcmTLSTransportLayer
{
public:
    using DcmTLSTransportLayer::DcmTLSTransportLayer;

    /** настройка класса согласно полям TLS профиля
     * @param profile - ссылка на профиль содержащий необходимую для установки TLS соединения информацию
     * @return EC_Normal если успех, иначе код ошибки
     */
    OFCondition configure(TLSConnectionProfile& profile);

    OFCondition authenticatePeerCertificate(const X509* certificate, const X509_STORE_CTX* storeContext) override;

    /** registers certificate as authenticated
     * @param skid - string, X.509 subject key identifier
     */
    void addPeerAuthenticationCertificate(const std::string& skid);

private:
    mutable std::shared_mutex m_layer_mutex;

    /// list of X.509 Subject Key Identifiers for authenticated certificates
    std::unordered_set<std::string> m_authenticated_certificates;
};

}
}
#endif  /// NSSOMI_NETWORK_LAYER_SSL_H