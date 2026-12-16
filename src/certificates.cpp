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

#include <somi/certificates.h>
#include <somi/global_logfactory.h>
#include <somi/crypto/error.h>
#include <somi/crypto/evp.h>
#include <somi/crypto/x509.h>
#include <somi/error.h>
#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/certificateentry.h>
#include <somi/properties/certificatetable.h>
#include <somi/properties/entity.h>
#include <somi/properties/index.h>
#include <functional>
#include <mutex>
#include <utility>

namespace somi
{

namespace access
{

CertificateManager::CertificateManager(somi::props::TableEntity<somi::props::CertificateTable>& table)
: TableManager<somi::props::TableEntity<somi::props::CertificateTable>>(table)
, SomiLogger(getLogStorageFactory(), SOMI_GLOBAL_LOG)
{
    m_opened = false;
}

CertificateManager::~CertificateManager()
{
    close();
}

bool CertificateManager::open()
{
    if (m_opened)
        return true;

    m_table.addEventListener(somi::props::TableEntity<somi::props::CertificateTable>::EventType::kRemove,
        "Certificates",
        [this]([[maybe_unused]] auto event,
            [[maybe_unused]] const auto& index,
            const auto& entry,
            [[maybe_unused]] const auto& change_mask,
            [[maybe_unused]] const auto& entry_meta)
        {
            std::unique_lock lock(m_certs_mutex);
            m_certs.erase(entry.fingerprint);
        });

    m_opened = true;

    return true;
}

void CertificateManager::close()
{
    if (!m_opened)
        return;

    m_table.removeEventListener(somi::props::TableEntity<somi::props::CertificateTable>::EventType::kAny, "Certificates");

    m_certs.clear();

    m_opened = false;
}

OFCondition CertificateManager::getCertificateByIndex(
    const index_type& index, std::shared_ptr<somi::crypto::x509::Certificate>& cert) const
{
    OFCondition cond = EC_Normal;

    if (!getEntry(index,
            [&cert, &cond]([[maybe_unused]] const auto& entry_index, const auto& entry)
            {
                cert = std::make_shared<somi::crypto::x509::Certificate>();
                if (cert.get() != nullptr)
                {
                    cond = cert->readString(entry.uri);
                }
                else
                    cond = EC_MemoryExhausted;
            }))
        return SOMI_CRYPTO_EC_FailedToLoadCertificate(std::to_string(index).c_str());

    return cond;
}

OFCondition CertificateManager::getCertificateByFingerprint(
    const std::string& fingerprint, std::shared_ptr<somi::crypto::x509::Certificate>& cert)
{
    {
        std::shared_lock lock(m_certs_mutex);
        auto it = m_certs.find(fingerprint);
        if (it != m_certs.end())
        {
            cert = it->second;
            return EC_Normal;
        }
    }

    index_type entry_index;

    if (m_table
            .getByFingerprint(fingerprint,
                [&entry_index](const auto& index, const entry_type&)
                {
                    entry_index = index;
                })
            .bad())
        return makeOFCondition(
            OFM_somibase, EC_SOMI_CertificateNotFound, OF_error, ("Certificate " + fingerprint + " not found").c_str());

    std::unique_lock lock(m_certs_mutex);

    // очевидно, нужно перепроверять
    auto it = m_certs.find(fingerprint);
    if (it != m_certs.end())
    {
        cert = it->second;
        return EC_Normal;
    }

    std::shared_ptr<somi::crypto::x509::Certificate> ptr;
    OFCondition cond = getCertificateByIndex(entry_index, ptr);
    if (cond.bad())
        return cond;

    m_certs[fingerprint] = ptr;
    cert = ptr;

    return EC_Normal;
}

OFCondition CertificateManager::getCertificateChain(const std::string& fingerprint, std::vector<ChainNode>& chain)
{
    std::vector<ChainNode> _chain;

    bool fetch_next = false;
    std::string fetch_id = fingerprint;
    do
    {
        bool node_found = false;
        ChainNode node;
        // ищем узел цепочки подходящий по fingerprint или по SKID
        m_table.getEach(
            [&fetch_id, &node, &node_found]([[maybe_unused]] const auto& index, const entry_type& entry) -> bool
            {
                if (fetch_id == entry.fingerprint || fetch_id == entry.skid)
                {
                    node_found = true;
                    node.fingerprint = entry.fingerprint;
                    node.akid = entry.akid;
                    node.skid = entry.skid;
                    return false;
                }
                return true;
            });

        fetch_next = false;

        if (node_found)
        {
            // продолжаем пополнять цепочку если последний найденный сертификат не корневой
            if (!node.akid.empty() && node.akid != node.skid)
            {
                fetch_next = true;
                fetch_id = node.akid;
            }
            _chain.emplace(_chain.begin(), node);
        }
    } while (fetch_next);

    // цепочка собрана, проверяем её на валидность
    if (_chain.empty() || (!_chain.front().akid.empty() && _chain.front().akid != _chain.front().skid))
        return makeOFCondition(OFM_somibase,
            EC_SOMI_CertificateChainNotFound,
            OF_error,
            ("Certificate chain for " + fingerprint + " not found or incomplete").c_str());

    chain = _chain;

    return EC_Normal;
}

OFCondition CertificateManager::getKeyByIndex(const index_type& index, std::shared_ptr<somi::crypto::evp::PKey>& pkey) const
{
    OFCondition cond = EC_Normal;

    if (!getEntry(index,
            [&pkey, &cond]([[maybe_unused]] const auto& entry_index, const auto& entry)
            {
                pkey = std::make_shared<somi::crypto::evp::PKey>();
                if (pkey.get() != nullptr)
                {
                    cond = pkey->readString(entry.privkeyuri);
                }
                else
                    cond = EC_MemoryExhausted;
            }))
        return SOMI_CRYPTO_EC_FailedToLoadPrivateKey(("entry index " + std::to_string(index)).c_str());

    return cond;
}

OFCondition CertificateManager::getKeyByFingerprint(
    const std::string& fingerprint, std::shared_ptr<somi::crypto::evp::PKey>& pkey)
{
    {
        std::shared_lock lock(m_keys_mutex);
        auto it = m_keys.find(fingerprint);
        if (it != m_keys.end())
        {
            pkey = it->second;
            return EC_Normal;
        }
    }

    bool entry_found = false;
    index_type entry_index;

    m_table.getByFingerprint(fingerprint,
        [&entry_found, &entry_index](const auto& index, const entry_type& entry)
        {
            if (entry.hasprivkey)
            {
                entry_found = true;
                entry_index = index;
            }
        });

    if (!entry_found)
        return makeOFCondition(
            OFM_somibase, EC_SOMI_PrivateKeyNotFound, OF_error, ("Private Key '" + fingerprint + "' not found").c_str());

    std::unique_lock lock(m_keys_mutex);

    // очевидно, нужно перепроверять
    auto it = m_keys.find(fingerprint);
    if (it != m_keys.end())
    {
        pkey = it->second;
        return EC_Normal;
    }

    std::shared_ptr<somi::crypto::evp::PKey> ptr;
    OFCondition cond = getKeyByIndex(entry_index, ptr);
    if (cond.bad())
        return cond;

    m_keys[fingerprint] = ptr;
    pkey = ptr;

    return EC_Normal;
}

}
}