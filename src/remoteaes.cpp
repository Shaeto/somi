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

#include <somi/remoteaes.h>
#include <somi/globals.h>
#include <somi/classes.h>
#include <somi/scripting/library.h>
#include <somi/automan.h>
#include <somi/stats.h>
#include <somi/aes.h>
#include <somi/certificates.h>
#include <somi/logaccess.h>
#include <somi/dicom/scudcm.h>
#include <dcmtk/dcmtls/tlsciphr.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/dicom/scu.h>
#include <somi/global_logfactory.h>
#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/layer.h>
#include <somi/net/ssl/layer.h>
#include <somi/properties.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/properties/aeremoteentry.h>
#include <somi/properties/aeremotetable.h>
#include <somi/properties/index.h>
#include <somi/scripting/factory.h>
#include <somi/utils/utils.h>
#include <ctime>
#include <algorithm>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct T_ASC_Association;

// максимальный размер кэша инициализированных объектов транспортного уровня
#define MAX_SIZE_TRANSPORT_LAYER_CACHE 100

// максимальный размер кэша конфигураций сервисов
#define MAX_SIZE_SERVICE_CONFIG_CACHE 100

// deAeRemoteManager
SomiAeRemoteManager::SomiAeRemoteManager(somi::props::AeRemoteTable& table)
: TableManager<somi::props::AeRemoteTable>(table)
, SomiLogger(getLogStorageFactory(), SOMI_REMOTEAE_LOG)
, m_opened(false)
, m_tlayer_cache(MAX_SIZE_TRANSPORT_LAYER_CACHE)
, m_config_cache(MAX_SIZE_SERVICE_CONFIG_CACHE)
{
}

SomiAeRemoteManager::~SomiAeRemoteManager()
{
    close();
}

bool SomiAeRemoteManager::open()
{
    if (m_opened)
        return true;

    using namespace somi::props;

    // удаление или изменение свойств устройства, добавление нового устройства с совпадающим адресом -
    // все это должно приводить к сбросу TLayer записи в кэше
    // также следим за состоянием некоторых скаляров связанных с удалёнными устройствами
    getPropertiesManager()->persistence().get_aeRemoteTable().addEventListener(TableEntity<AeRemoteTable>::EventType::kAny,
        "somi::dicom::SomiAeRemoteManager",
        [this](auto event,
            const auto& index,
            const auto& entry,
            [[maybe_unused]] const auto& change_mask,
            [[maybe_unused]] const auto& entry_meta)
        {
            switch (event)
            {
                case TableEntity<AeRemoteTable>::EventType::kAdd:
                case TableEntity<AeRemoteTable>::EventType::kSet:
                case TableEntity<AeRemoteTable>::EventType::kRemove:
                    m_tlayer_cache.invalidate(
                        [&event, &index, &entry](const auto& key, const auto& value)
                        {
                            // удаляем кэшированные записи по индексу или адресу
                            return (value.first.has_value() && value.first.value() == index)
                                || (event == TableEntity<AeRemoteTable>::EventType::kAdd && key == entry.address);
                        },
                        [this](const auto& cache_key, [[maybe_unused]] const auto& cache_value)
                        {
                            _somiVLOG_DEBUG("Invalidate Transport Layer cache entry %s", cache_key.toString().c_str());
                        });
                    m_config_cache.invalidate(
                        [&event, &index, &entry](const auto& key, const auto& value)
                        {
                            // удаляем кэшированные записи по индексу или адресу
                            return (value.first.has_value() && value.first.value() == index)
                                || (event == TableEntity<AeRemoteTable>::EventType::kAdd && key == entry.address);
                        },
                        [this](const auto& cache_key, [[maybe_unused]] const auto& cache_value)
                        {
                            _somiVLOG_DEBUG("Invalidate DICOM Net configuration cache entry %s", cache_key.toString().c_str());
                        });
                    break;
                default:
                    break;
            }

            // обновляем состояние статистических скаляров
            switch (event)
            {
                case somi::props::TableEntity<AeRemoteTable>::EventType::kLoad:
                case somi::props::TableEntity<AeRemoteTable>::EventType::kAdd:
                    getPropertiesManager()->persistence().get_aeRemoteNumber().update(
                        [](auto& scalar)
                        {
                            scalar.aeRemoteNumber++;
                            return true;
                        });
                    break;
                case TableEntity<AeRemoteTable>::EventType::kRemove:
                    getPropertiesManager()->persistence().get_aeRemoteNumber().update(
                        [](auto& scalar)
                        {
                            if (scalar.aeRemoteNumber == 0)
                                return false;
                            scalar.aeRemoteNumber--;
                            return true;
                        });
                    break;
                default:
                    break;
            }
        });

    m_opened = true;

    return true;
}

void SomiAeRemoteManager::close()
{
    if (!m_opened)
        return;

    using namespace somi::props;

    getPropertiesManager()->persistence().get_aeRemoteTable().removeEventListener(
        TableEntity<AeRemoteTable>::EventType::kAny, "somi::dicom::SomiAeRemoteManager");

    m_opened = false;
}

bool SomiAeRemoteManager::getEntryByUID(
    const std::string& uid, const std::function<void(const index_type& index, const entry_type& entry)>& reader) const
{
    bool found_entry = false;

    m_table.getEach(
        [&reader, &uid, &found_entry](const auto& idx, const auto& entry) -> bool
        {
            if (entry.uid == uid)
            {
                found_entry = true;
                if (reader)
                    reader(idx, entry);
                return false;
            }
            return true;
        });

    return found_entry;
}

bool SomiAeRemoteManager::findEntry(MatchType match_type,
    const somi::net::Address& address,
    const std::function<void(const index_type& index, const entry_type& entry)>& reader) const
{
    if (address.scheme().typeof() == somi::net::Scheme::Type::config)
    {
        // we wait for config:///aeRemoteTable/[index]

        if (address.path().components().size() != 2 || address.path().components()[0] != "aeRemoteTable")
            return false;

        std::string index = address.path().components()[1];

        try
        {
            return m_table
                .get(std::stoul(index),
                    [&reader](const auto& idx, const entry_type& e)
                    {
                        if (reader)
                            reader(idx, e);
                    })
                .good();
        }
        catch (const std::exception& e)
        {
            _somiVLOG_ERR("Invalid entry index provided [%s]", index.c_str());
        }
        return false;
    }

    bool found_entry = false;

    // ищем на полное совпадение по адресу
    m_table.getEach(
        [&reader, &address, &found_entry](const auto& idx, const auto& e) -> bool
        {
            if (e.address.matches(address))
            {
                if (reader)
                    reader(idx, e);
                found_entry = true;
                return false;
            }
            return true;
        });

    // если параметр match_type позволяет - ищем по упрощённым условиям
    if (!found_entry && match_type != kFull)
    {
        m_table.getEach(
            [&reader, &address, &found_entry, match_type](const auto& idx, const auto& e) -> bool
            {
                auto schema = e.address.scheme().typeof();

                switch (match_type)
                {
                    case kAnySchemaSameAE:
                        if ((schema == somi::net::Scheme::Type::dicom || schema == somi::net::Scheme::Type::dicoms
                                || schema == somi::net::Scheme::Type::dicomweb || schema == somi::net::Scheme::Type::dicomwebs)
                            && e.address.path().matches(address.path()))
                        {
                            if (reader)
                                reader(idx, e);
                            found_entry = true;
                            return false;
                        }
                        break;
                    case kAnySchemaSameAE_HostOrPort:
                        if ((schema == somi::net::Scheme::Type::dicom || schema == somi::net::Scheme::Type::dicoms
                                || schema == somi::net::Scheme::Type::dicomweb || schema == somi::net::Scheme::Type::dicomwebs)
                            && e.address.path().matches(address.path())
                            && (e.address.host().matches(address.host()) || e.address.port().matches(address.port())))
                        {
                            if (reader)
                                reader(idx, e);
                            found_entry = true;
                            return false;
                        }
                        break;
                    case kFull:
                        // cppcheck
                        break;
                }
                return true;
            });
    }

    return found_entry;
}

bool SomiAeRemoteManager::entryExists(const somi::net::Address& address) const
{
    return findEntry(kFull,
        address,
        [](const index_type&, const entry_type&)
        {
        });
}

size_t SomiAeRemoteManager::monitoringList(std::map<index_type, unsigned int>& list) const
{
    return m_table.getEach(
        [&list](const auto& idx, const auto& e) -> bool
        {
            if (e.checkConnection > 0)
            {
                list[idx] = e.checkConnection;
            }
            return true;
        });
}

OFCondition SomiAeRemoteManager::allocTransportLayer(
    const somi::net::Address& address, std::shared_ptr<somi::net::Layer>& transportLayer)
{
    // проверяем, вдруг уже запись есть в кэше?
    if (m_tlayer_cache.get(address,
            [&transportLayer](const auto& value)
            {
                transportLayer = value.second.tLayer;
            }))
        return EC_Normal;

    std::optional<index_type> entry_index;
    entry_type entry_record;

    if (!findEntry(MatchType::kFull,
            address,
            [&entry_index, &entry_record](const auto& index, const auto& entry) -> void
            {
                // копируем данные записи
                entry_index = index;
                entry_record = entry;
            }))
    {
        // такого удаленного устройства нет, используем настройки по умолчанию
        entry_record.address = address;
        entry_record.enabled = true;
        if (address.scheme().isSecure())
        {
            entry_record.certVerification = somi::props::AeRemoteEntry::CertVerification::kIgnoreCertificate;
        }
        _somiVLOG_DEBUG("Create Transport Layer cache entry %s based on default settings", address.toString().c_str());
    }
    else
    {
        _somiVLOG_DEBUG("Create Transport Layer cache entry %s based on record %s (%s)",
            address.toString().c_str(),
            std::to_string(entry_index.value()).c_str(),
            entry_record.address.toString().c_str());
    }

    if (!entry_record.address.isSecure())
    {
        // создаем TCP версию объекта
        std::shared_ptr<somi::net::Layer> tLayer = std::make_shared<somi::net::Layer>();
        if (tLayer.get() == nullptr)
            return EC_MemoryExhausted;

        transportLayer = tLayer;

        // добавляем в кэш
        m_tlayer_cache.set(address,
            std::make_pair(entry_index, _SomiAeRemoteTransport{ getUpTimeSeconds(), tLayer }),
            [this](const auto& key, const auto& value)
            {
                // может помочь с настройкой размера кэша
                _somiVLOG_DEBUG("Transport layer cache item %s:%s removed",
                    key.toString().c_str(),
                    value.first.has_value() ? std::to_string(value.first.value()).c_str() : "??");
            });

        return EC_Normal;
    }

    // TLS
    std::shared_ptr<somi::net::LayerSSL> tLayer = std::make_shared<somi::net::LayerSSL>(NET_REQUESTOR, nullptr, false);
    if (tLayer.get() == nullptr)
        return EC_MemoryExhausted;

    // инициализируем структуру описывающую профиль настроек TLS соединений
    somi::net::TLSConnectionProfile tls_layer_profile(
        SomiAeRemoteManager::tlsProfile(entry_record.secureTransportConnectionProfile),
        SomiAeRemoteManager::certVerification(entry_record.certVerification));

    tls_layer_profile.additionalCipherSuites = entry_record.additionalCipherSuites;

    OFCondition cond;

    // в данный момент DCMTK конфигурирует DH params по умолчанию самостоятельно
#if 0
    // read from file SOMI DH params
    tls_layer_profile.dhparams = std::make_shared<somi::crypto::evp::DHParams>();
    if (tls_layer_profile.dhparams.get() == nullptr)
        return EC_MemoryExhausted;

    cond = tls_layer_profile.dhparams->readFile(getDefaultDHFile());
    if (cond.bad())
        return cond;
#endif

    if (entry_record.certificate.length())
    {
        // если указана ссылка на сертификат грузим его как и соответствующий ключ
        cond = getCertificateManager()->getCertificateByFingerprint(entry_record.certificate, tls_layer_profile.certificate);
        if (cond.bad())
        {
            _somiVLOG_ERR("Failed to load certificate %s: %s", entry_record.certificate.c_str(), cond.text());
            return cond;
        }

        cond = getCertificateManager()->getKeyByFingerprint(entry_record.certificate, tls_layer_profile.privatekey);
        if (cond.bad())
        {
            _somiVLOG_ERR("Failed to load private key for certificate %s: %s", entry_record.certificate.c_str(), cond.text());
            return cond;
        }
    }

    // для контроля отсутствия дубликатов в списках доверенных
    std::unordered_set<std::string> added_certs;

    // загружаем доверенные сертификаты удалённых устройств и связанные с ними цепочки
    for (const auto& tcert_id : entry_record.trustedCerts)
    {
        std::vector<somi::access::CertificateManager::ChainNode> chain;
        cond = getCertificateManager()->getCertificateChain(tcert_id, chain);
        if (cond.bad())
        {
            _somiVLOG_ERR("Failed to load chain for certificate %s: %s", entry_record.certificate.c_str(), cond.text());
            return cond;
        }

        bool auth_added = false;
        for (auto it = chain.rbegin(); it != chain.rend(); it++)
        {
            const auto& c = *it;
            // такой сертификат уже в списке ?
            if (added_certs.count(c.fingerprint) == 0)
            {
                // нет, добавляем
                std::shared_ptr<somi::crypto::x509::Certificate> cert;
                cond = getCertificateManager()->getCertificateByFingerprint(c.fingerprint, cert);
                if (cond.bad())
                {
                    _somiVLOG_ERR("Failed to load certificate %s: %s", entry_record.certificate.c_str(), cond.text());
                    return cond;
                }
                tls_layer_profile.trustedCertificates.emplace_back(cert);
                if (!auth_added)
                {
                    // последний элемент цепочки должен быть добавлен в авторизованные
                    tls_layer_profile.authenticatedCertificates.push_back(cert);
                    _somiVLOG_WARN(
                        "Certificate %s added as authorized for client %s", c.fingerprint.c_str(), address.toString().c_str());
                    auth_added = true;
                }
                added_certs.insert(c.fingerprint);
            }
        }
    }

    // проводим настройку экземпляра транспортного класса
    cond = tLayer->configure(tls_layer_profile);
    if (cond.bad())
    {
        _somiVLOG_ERR("Failed to configure transport layer: %s", cond.text());
        return cond;
    }

    transportLayer = tLayer;

    // добавляем ссылку на экземпляр транспортного класса в кэш
    m_tlayer_cache.set(address,
        std::make_pair(entry_index, _SomiAeRemoteTransport{ getUpTimeSeconds(), std::move(tLayer) }),
        [this](const auto& key, const auto& value)
        {
            // может помочь с настройкой размера кэша
            _somiVLOG_DEBUG("Transport layer cache item %s:%s removed",
                key.toString(),
                value.first.has_value() ? std::to_string(value.first.value()) : std::string("??"));
        });

    return EC_Normal;
}

OFCondition SomiAeRemoteManager::getRemoteConfiguration(const somi::net::Address& address,
    unsigned int& connectTimeout,
    unsigned int& transferTimeout,
    unsigned int& maxSendPDULength)
{
    // проверяем, вдруг уже запись есть в кэше?
    if (!m_config_cache.get(address,
            [&connectTimeout, &transferTimeout, &maxSendPDULength](const auto& value)
            {
                // да, есть, возвращаем
                connectTimeout = value.second.connectTimeout;
                transferTimeout = value.second.transferTimeout;
                maxSendPDULength = value.second.maxSendPDULength;
            }))
    {
        // нет, ищем

        std::optional<index_type> entry_index;

        if (findEntry(MatchType::kFull,
                address,
                [&entry_index, &connectTimeout, &transferTimeout, &maxSendPDULength](
                    const auto& index, const auto& entry) -> void
                {
                    // копируем только то что нужно
                    entry_index = index;
                    connectTimeout = entry.timeout;
                    transferTimeout = entry.timeout;
                    maxSendPDULength = entry.pduSize;
                }))
        {
            _somiVLOG_DEBUG("Create DICOM Net configuration cache entry %s based on record %s",
                address.toString(),
                std::to_string(entry_index.value()));
        }
        else
        {
            _somiVLOG_DEBUG("Create DICOM Net configuration cache entry %s based on default settings", address.toString());
            entry_type entry;
            connectTimeout = entry.timeout;
            transferTimeout = entry.timeout;
            maxSendPDULength = entry.pduSize;
        }

        // добавляем конфигурацию в кэш
        m_config_cache.set(address,
            std::make_pair(
                entry_index, _SomiAeRemoteConfig{ getUpTimeSeconds(), connectTimeout, transferTimeout, maxSendPDULength }),
            [this](const auto& key, const auto& value)
            {
                // может помочь с настройкой размера кэша
                _somiVLOG_DEBUG("Config cache item %s:%s removed",
                    key.toString(),
                    value.first.has_value() ? std::to_string(value.first.value()) : std::string("??"));
            });
    }

    // проверяем таймауты и при необходимости нормализуем
    connectTimeout = getAES()->getTimeout(connectTimeout);
    transferTimeout = getAES()->getTimeout(transferTimeout);

    return EC_Normal;
}

OFCondition SomiAeRemoteManager::set_aeRemoteLastCheckConnectionStatus(
    index_type index, somi::props::AeRemoteEntry::LastCheckConnectionStatus status)
{
    return m_table.set(index,
        [&status]([[maybe_unused]] const auto& idx, auto& e, [[maybe_unused]] const auto& u) -> OFCondition
        {
            e.lastCheckConnectionStatus = status;
            return EC_Normal;
        });
}

OFCondition SomiAeRemoteManager::report_aeRemoteLastCheckConnectionStatus(
    index_type index, somi::props::AeRemoteEntry::LastCheckConnectionStatus status)
{
    return m_table.set(index,
        [&status]([[maybe_unused]] const auto& idx, auto& e, [[maybe_unused]] const auto& u) -> OFCondition
        {
            e.lastCheckConnectionStatus = status;
            e.lastCheckConnectionDate = time(nullptr);
            e.checkConnectionNumTries++;
            if (status == somi::props::AeRemoteEntry::LastCheckConnectionStatus::kDccDied)
                e.checkConnectionNumFailed++;
            return EC_Normal;
        });
}

OFCondition SomiAeRemoteManager::openSCU(MatchType match_type,
    somi::net::Address callingAddress,
    somi::net::Address calledAddress,
    std::unique_ptr<somi::dicom::scu>& scu,
    unsigned int timeout)
{
    // индексы устройств на основании конфигураций которых строятся
    // правила утверждения списка DICOM классов и синтаксисов передачи
    std::optional<unsigned long> idx_local_device_classes;
    std::optional<unsigned long> idx_remote_device_classes;

    // получаем адрес устройства через поиск
    if (!findEntry(match_type,
            calledAddress,
            [&calledAddress, &idx_remote_device_classes](const auto& idx, const auto& entry)
            {
                idx_remote_device_classes = idx;
                calledAddress = entry.address;
                return false;
            })
        && !calledAddress.defined())
        return EC_IllegalParameter;

    // распределяем транспортный уровень соответствующий адресу и, опционально, настройкам в свойствах
    std::shared_ptr<somi::net::Layer> layer;
    OFCondition cond = allocTransportLayer(calledAddress, layer);
    if (cond.bad())
        return cond;

    auto scu_ = std::make_unique<somi::dicom::scudcm>(*this,
        somi::dicom::scu_context(getWorkPath(),
            getSOPClassManager(),
            getAutomationManager(),
            getStatKeyManager(),
            getAccessLogger(),
            somi::lua::getFactory()));

    unsigned int connectTimeout;
    unsigned int transferTimeout;
    unsigned int pduSize;


    cond = getRemoteConfiguration(calledAddress, connectTimeout, transferTimeout, pduSize);
    if (cond.bad())
        return cond;

    if (timeout)
    {
        connectTimeout = timeout;
        transferTimeout = timeout;
    }

    cond = scu_->open(callingAddress,
        calledAddress,
        layer,
        connectTimeout,
        transferTimeout,
        false,
        pduSize,
        idx_local_device_classes,
        idx_remote_device_classes);

    if (cond.bad())
        return cond;

    scu = std::move(scu_);
    return EC_Normal;
}

OFCondition SomiAeRemoteManager::openSCU(
    somi::net::Address callingAddress, index_type calledIndex, std::unique_ptr<somi::dicom::scu>& scu, unsigned int timeout)
{
    somi::net::Address calledAddress;

    // получаем адрес устройства
    OFCondition cond = m_table.get(calledIndex,
        [&calledAddress]([[maybe_unused]] const auto& idx, const auto& e)
        {
            calledAddress = e.address;
        });
    if (cond.bad())
        return cond;

    // распределяем транспортный уровень соответствующий адресу и, опционально, настройкам в свойствах
    std::shared_ptr<somi::net::Layer> layer;
    cond = allocTransportLayer(calledAddress, layer);
    if (cond.bad())
        return cond;

    auto scu_ = std::make_unique<somi::dicom::scudcm>(*this,
        somi::dicom::scu_context(getWorkPath(),
            getSOPClassManager(),
            getAutomationManager(),
            getStatKeyManager(),
            getAccessLogger(),
            somi::lua::getFactory()));

    unsigned int connectTimeout;
    unsigned int transferTimeout;
    unsigned int pduSize;

    // индексы устройств на основании конфигураций которых строятся
    // правила утверждения списка DICOM классов и синтаксисов передачи
    std::optional<unsigned long> idx_local_device_classes;
    std::optional<unsigned long> idx_remote_device_classes = calledIndex;

    cond = getRemoteConfiguration(calledAddress, connectTimeout, transferTimeout, pduSize);
    if (cond.bad())
        return cond;

    if (timeout)
    {
        connectTimeout = timeout;
        transferTimeout = timeout;
    }

    cond = scu_->open(callingAddress,
        calledAddress,
        layer,
        connectTimeout,
        transferTimeout,
        false,
        pduSize,
        idx_local_device_classes,
        idx_remote_device_classes);

    if (cond.bad())
        return cond;

    scu = std::move(scu_);
    return EC_Normal;
}

OFCondition SomiAeRemoteManager::openSCU(T_ASC_Association* assoc, bool acceptor, std::unique_ptr<somi::dicom::scu>& scu) const
{
    auto scu_ = std::make_unique<somi::dicom::scudcm>(*this,
        somi::dicom::scu_context(getWorkPath(),
            getSOPClassManager(),
            getAutomationManager(),
            getStatKeyManager(),
            getAccessLogger(),
            somi::lua::getFactory()));

    OFCondition cond = scu_->open(assoc, acceptor);
    if (cond.bad())
        return cond;

    scu = std::move(scu_);
    return EC_Normal;
}

somi::net::Addresses SomiAeRemoteManager::resolve(const somi::net::Address& address) const
{
    somi::net::Addresses ra;

    if (address.scheme().typeof() == somi::net::Scheme::Type::config)
    {
        // we wait for config:///aeRemoteTable/[index] or config://aeRemoteTable/#tag

        if (address.path().components().size() != 2 || address.path().components()[0] != "aeRemoteTable")
            return ra;

        std::string str_tag_or_id = address.path().components()[1];

        if (str_tag_or_id.length() && str_tag_or_id[0] == '#')
        {
            m_table.getEach(
                [&ra, &str_tag_or_id]([[maybe_unused]] const auto& idx, const auto& e) -> bool
                {
                    auto it = e.tags.find("group");
                    if (it != e.tags.end())
                    {
                        if (std::any_of(it->second.cbegin(),
                                it->second.cend(),
                                [&str_tag_or_id](const auto& n)
                                {
                                    return n == str_tag_or_id;
                                }))
                            ra.push_back(e.address);
                    }
                    return true;
                });
        }
        else
        {
            try
            {
                m_table.get(std::stoul(str_tag_or_id),
                    [&ra]([[maybe_unused]] const auto& idx, const auto& e)
                    {
                        ra.push_back(e.address);
                    });
            }
            catch (const std::exception& e)
            {
                _somiVLOG_ERR("Invalid entry index provided [%s]", str_tag_or_id.c_str());
            }
        }
    }
    else
    {
        // leave address as is and return it back to caller
        ra.push_back(address);
    }

    return ra;
}

bool SomiAeRemoteManager::updateEntry(const somi::net::Address& address,
    const std::function<bool(const index_type& index, entry_type& entry, typename entry_type::ChangeMask& change_mask)>&
        updater)
{
    index_type update_index;

    if (!updater)
        return false;

    if (findEntry(kFull,
            address,
            [&update_index](const auto& index, [[maybe_unused]] const auto& entry)
            {
                update_index = index;
            }))
    {
        return m_table
            .update(update_index,
                [&updater](const auto& index, auto& entry, auto& change_mask) -> bool
                {
                    return updater(index, entry, change_mask);
                })
            .good();
    }
    return false;
}

void SomiAeRemoteManager::updateDICOMSent(const index_type& index, unsigned long studies, unsigned long images)
{
    if (studies || images)
        m_table.update(index,
            [studies, images]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
            {
                using EntryType = std::remove_cvref_t<decltype(entry)>;
                somi::props::add_and_track(EntryType::Fields::ImagesSent, entry, images, change_mask);
                somi::props::add_and_track(
                    EntryType::Fields::StudiesSent, entry, static_cast<unsigned int>(studies), change_mask);
                return true;
            });
}

void SomiAeRemoteManager::updateDICOMReceived(const index_type& index, unsigned long studies, unsigned long images)
{
    if (studies || images)
        m_table.update(index,
            [studies, images]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
            {
                using EntryType = std::remove_cvref_t<decltype(entry)>;
                somi::props::add_and_track(EntryType::Fields::ImagesReceived, entry, images, change_mask);
                somi::props::add_and_track(
                    EntryType::Fields::StudiesReceived, entry, static_cast<unsigned int>(studies), change_mask);
                return true;
            });
}

void SomiAeRemoteManager::updateTableNetworkStatistic(
    unsigned long index, uint64_t received, uint64_t receive_time, uint64_t sent, uint64_t sent_orig, uint64_t transmit_time)
{
    m_table.update(index,
        [=]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
        {
            using EntryType = std::remove_cvref_t<decltype(entry)>;
            somi::props::add_and_track(EntryType::Fields::TransmitTime, entry, transmit_time, change_mask);
            somi::props::add_and_track(EntryType::Fields::ReceiveTime, entry, receive_time, change_mask);
            somi::props::add_and_track(EntryType::Fields::BytesReceived, entry, received, change_mask);
            somi::props::add_and_track(EntryType::Fields::BytesSent, entry, sent, change_mask);
            somi::props::add_and_track(EntryType::Fields::BytesOriginated, entry, sent_orig, change_mask);
            return true;
        });
}

DcmTLSSecurityProfile SomiAeRemoteManager::tlsProfile(somi::props::AeRemoteEntry::SecureTransportConnectionProfile value)
{
    switch (value)
    {
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kNONE:
            return TSP_Profile_None;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBASIC:
            return TSP_Profile_Basic;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kAES:
            return TSP_Profile_AES;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBCP_195_EXT:
            return TSP_Profile_BCP195_Extended;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBCP_195_ND:
            return TSP_Profile_BCP195_ND;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBCP_195_RFC_8996_MOD:
            return TSP_Profile_BCP_195_RFC_8996_Modified;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBCP_195_RFC_8996:
            return TSP_Profile_BCP_195_RFC_8996;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBCP_195:
            return TSP_Profile_BCP195;
    }
    return TSP_Profile_BCP195;
}

DcmCertificateVerification SomiAeRemoteManager::certVerification(somi::props::AeRemoteEntry::CertVerification value)
{
    switch (value)
    {
        case somi::props::AeRemoteEntry::CertVerification::kIgnoreCertificate:
            return DCV_ignoreCertificate;
        case somi::props::AeRemoteEntry::CertVerification::kCheckCertificate:
            return DCV_checkCertificate;
        case somi::props::AeRemoteEntry::CertVerification::kRequireCertificate:
            return DCV_requireCertificate;
    }
    return DCV_requireCertificate;
}

enum_somiLogLevel SomiAeRemoteManager::logLevel(somi::props::AeRemoteEntry::LogLevel value)
{
    switch (value)
    {
        case somi::props::AeRemoteEntry::LogLevel::kDefault:
            return DELL_default;
        case somi::props::AeRemoteEntry::LogLevel::kNone:
            return DELL_none;
        case somi::props::AeRemoteEntry::LogLevel::kError:
            return DELL_error;
        case somi::props::AeRemoteEntry::LogLevel::kWarning:
            return DELL_warning;
        case somi::props::AeRemoteEntry::LogLevel::kNotification:
            return DELL_notice;
        case somi::props::AeRemoteEntry::LogLevel::kInformational:
            return DELL_informational;
        case somi::props::AeRemoteEntry::LogLevel::kDebug:
            return DELL_debug;
    }
    return DELL_default;
}

std::string SomiAeRemoteManager::entryName(const index_type& index, const entry_type& entry)
{
    return std::string("[") + entry.address.toString() + "]." + std::to_string(index);
}
