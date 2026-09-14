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

#ifndef NSSOMI_CERTIFICATES_H
#define NSSOMI_CERTIFICATES_H

#include <somi/crypto/x509.h>
#include <somi/crypto/evp.h>
#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/certificatetable.h>
#include <somi/properties/entity.h>
#include <dcmtk/ofstd/ofcond.h>
#include <memory>
#include <shared_mutex>
#include <map>
#include <string>
#include <vector>

namespace somi
{
namespace crypto {
namespace evp {
class PKey;
}  // namespace evp
namespace x509 {
class Certificate;
}  // namespace x509
}  // namespace crypto

namespace access
{

class CertificateManager : public somi::TableManager<somi::props::TableEntity<somi::props::CertificateTable>>, public SomiLogger
{
public:
    struct ChainNode
    {
        // certificate fingerprint
        std::string fingerprint;
        // Authority Key Identifier
        std::string akid;
        // Subject Key Identifier
        std::string skid;
    };

public:
    CertificateManager(somi::props::TableEntity<somi::props::CertificateTable>& table);
    ~CertificateManager() override;

    // инициализация менеджера сертификатов
    bool open();

    // закрытие менеджера сертификатов
    void close();

    // получить копию ссылки на сертификат X509 используя уникальный идентификатор сертификата (поле fingerprint)
    OFCondition getCertificateByFingerprint(
        const std::string& fingerprint, std::shared_ptr<somi::crypto::x509::Certificate>& cert);

    // вычислить и вернуть список сертификатов представляющий собой цепочку от искомого узла до корневого сертификата
    // включительно при успешном выполнении функция гарантирует полноту цепочки
    OFCondition getCertificateChain(const std::string& fingerprint, std::vector<ChainNode>& chain);

    // получить копию ссылки EVP_PKEY на ключ сертификата используя уникальный идентификатор сертификата (поле fingerprint)
    OFCondition getKeyByFingerprint(const std::string& fingerprint, std::shared_ptr<somi::crypto::evp::PKey>& pkey);

protected:
    // получить копию ссылки на сертификат X509 используя значение индекса записи в таблице
    OFCondition getCertificateByIndex(const index_type& index, std::shared_ptr<somi::crypto::x509::Certificate>& cert) const;

    // получить копию ссылки EVP_PKEY на ключ сертификата используя значение индекса записи в таблице
    OFCondition getKeyByIndex(const index_type& index, std::shared_ptr<somi::crypto::evp::PKey>& pkey) const;

private:
    bool m_opened;

    std::shared_mutex m_certs_mutex;
    std::map<std::string, std::shared_ptr<somi::crypto::x509::Certificate>> m_certs;

    std::shared_mutex m_keys_mutex;
    std::map<std::string, std::shared_ptr<somi::crypto::evp::PKey>> m_keys;
};

}
}
#endif  // NSSOMI_CERTIFICATES_H