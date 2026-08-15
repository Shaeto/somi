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