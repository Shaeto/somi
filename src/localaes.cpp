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

#include <somi/localaes.h>
#include <somi/globals.h>
#include <somi/properties/library.h>
#include <somi/global_logfactory.h>
#include <somi/certificates.h>
#include <somi/properties/man.h>
#include <somi/net/ssl/layer.h>
#include <somi/utils/utils.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmnet/assoc.h>
#include <somi/logfactory.h>
#include <somi/lru.h>
#include <somi/net/address.h>
#include <somi/net/layer.h>
#include <somi/net/profile.h>
#include <somi/properties.h>
#include <somi/properties/aelocaltable.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/index.h>
#include <algorithm>
#include <exception>
#include <map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace somi
{
namespace crypto
{
namespace x509
{
class Certificate;
}  // namespace x509
}  // namespace crypto
}  // namespace somi

// максимальный размер кэша инициализированных объектов транспортного уровня
#define MAX_SIZE_TRANSPORT_LAYER_CACHE 100

// максимальный размер кэша конфигураций сервисов
#define MAX_SIZE_SERVICE_CONFIG_CACHE 100

SomiAeLocalManager::SomiAeLocalManager(somi::props::AeLocalTable& table)
: TableManager<somi::props::AeLocalTable>(table)
, SomiLogger(getLogStorageFactory(), SOMI_LOCALAE_LOG)
, m_opened(false)
, m_tlayer_cache(MAX_SIZE_TRANSPORT_LAYER_CACHE)
, m_config_cache(MAX_SIZE_SERVICE_CONFIG_CACHE)
{
}

SomiAeLocalManager::~SomiAeLocalManager()
{
    close();
}

bool SomiAeLocalManager::open()
{
    if (m_opened)
        return true;

    using namespace somi::props;

    // удаление или изменение свойств устройства должно приводить к сбросу TLayer записи в кэше
    // также следим за состоянием некоторых скаляров связанных с локальными устройствами
    getPropertiesManager()->persistence().get_aeLocalTable().addEventListener(TableEntity<AeLocalTable>::EventType::kAny,
        "somi::dicom::SomiAeLocalManager",
        [this](auto event,
            const auto& index,
            [[maybe_unused]] const auto& entry,
            [[maybe_unused]] const auto& change_mask,
            [[maybe_unused]] const auto& entry_meta)
        {
            switch (event)
            {
                case TableEntity<AeLocalTable>::EventType::kSet:
                case TableEntity<AeLocalTable>::EventType::kRemove:
                    m_tlayer_cache.invalidate(
                        [&index]([[maybe_unused]] const auto& key, const auto& value)
                        {
                            return value.first == index;
                        },
                        [this](const auto& cache_key, [[maybe_unused]] const auto& cache_value)
                        {
                            _somiVLOG_DEBUG("Invalidate Transport Layer cache entry %s", cache_key.toString().c_str());
                        });
                    m_config_cache.invalidate(
                        [&index]([[maybe_unused]] const auto& key, const auto& value)
                        {
                            return value.first == index;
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
                case somi::props::TableEntity<AeLocalTable>::EventType::kLoad:
                case somi::props::TableEntity<AeLocalTable>::EventType::kAdd:
                    getPropertiesManager()->persistence().get_aeLocalNumber().update(
                        [](auto& scalar)
                        {
                            scalar.aeLocalNumber++;
                            return true;
                        });
                    break;
                case TableEntity<AeLocalTable>::EventType::kRemove:
                    getPropertiesManager()->persistence().get_aeLocalNumber().update(
                        [](auto& scalar)
                        {
                            if (scalar.aeLocalNumber == 0)
                                return false;
                            scalar.aeLocalNumber--;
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

void SomiAeLocalManager::close()
{
    if (!m_opened)
        return;

    using namespace somi::props;

    getPropertiesManager()->persistence().get_aeLocalTable().removeEventListener(
        TableEntity<AeLocalTable>::EventType::kAny, "somi::dicom::SomiAeLocalManager");

    m_opened = false;
}

bool SomiAeLocalManager::findEntry(
    const somi::net::Address& address, std::function<void(const index_type& index, const entry_type& entry)> reader) const
{
    if (address.scheme().typeof() == somi::net::Scheme::Type::config)
    {
        // we wait for config:///aeLocalTable/[index]

        if (address.path().components().size() != 2 || address.path().components()[0] != "aeLocalTable")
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

    bool entry_found = false;
    bool promisc_ae_found = false;
    somi::props::AeLocalTable::index_type promisc_ae_entry_index;

    // первый этап - ищем запись с адресом имеющим такую же полноту указания атрибутов
    // например если у искомого адреса есть нормальный адрес хоста (не *) то мы подбираем из записей
    // с таким же состоянием этого атрибута
    // пример: ищем по адресу dicom://172.16.1.10:104/ae1, есть две записи
    // (1) dicom://*:104/ae1
    // (2) dicom://172.16.1.10:104/ae1
    // будет выбрана запись (2)
    if (address.host().defined() || address.port().defined() || address.path().defined())
    {
        m_table.getEach(
            [&reader, &address, &entry_found, &promisc_ae_found, &promisc_ae_entry_index](
                const auto& idx, const entry_type& e) -> bool
            {
                if ((address.scheme().defined() && !e.address.scheme().defined())
                    || !e.address.scheme().matches(address.scheme()))
                    return true;
                if ((address.host().defined() && !e.address.host().defined()) || !e.address.host().matches(address.host()))
                    return true;
                if ((address.port().defined() && !e.address.port().defined()) || !e.address.port().matches(address.port()))
                    return true;
                if ((address.path().defined() && !e.address.path().defined()) || !e.address.path().matches(address.path()))
                {
                    //  сохраняем информацию об устройстве принимающем любые ae (promiscuous mode)
                    if (!promisc_ae_found
                        && (e.address.path().typeof() == somi::net::Path::Type::any
                            || e.address.path().typeof() == somi::net::Path::Type::anyknown))
                    {
                        promisc_ae_found = true;
                        promisc_ae_entry_index = idx;
                    }
                    return true;
                }
                entry_found = true;
                if (reader)
                    reader(idx, e);
                // конец поиска
                return false;
            });

        if (entry_found)
            return true;
    }

    // повторяем поиск разрешая атрибуту имени адреса сервиса значение = "любое"
    m_table.getEach(
        [&reader, &address, &entry_found](const auto& idx, const entry_type& e) -> bool
        {
            if ((address.scheme().defined() && !e.address.scheme().defined()) || !e.address.scheme().matches(address.scheme()))
                return true;
            if (!e.address.host().matches(address.host()))
                return true;
            if (!e.address.port().matches(address.port()))
                return true;
            if ((address.path().defined() && !e.address.path().defined()) || !e.address.path().matches(address.path()))
                return true;

            entry_found = true;
            if (reader)
                reader(idx, e);
            // конец поиска
            return false;
        });

    if (entry_found)
        return true;

    // и последний шанс - используем запись подходящую по TCP параметрам и имеющую режим DICOM AE title = любой
    if (promisc_ae_found)
    {
        return m_table
            .get(promisc_ae_entry_index,
                [&reader](const auto& idx, const entry_type& e)
                {
                    if (reader)
                        reader(idx, e);
                })
            .good();
    }

    return false;
}

bool SomiAeLocalManager::updateEntry(const somi::net::Address& address,
    std::function<bool(const index_type& index, entry_type& entry, typename entry_type::ChangeMask& change_mask)> updater)
{
    if (!updater)
        return false;

    index_type update_index;

    if (findEntry(address,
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

somi::net::Addresses SomiAeLocalManager::resolve(const somi::net::Address& address) const
{
    somi::net::Addresses ra;

    if (address.scheme().typeof() == somi::net::Scheme::Type::config)
    {
        // we wait for config:///aeLocalTable/[index] or config://aeLocalTable/#tag

        if (address.path().components().size() != 2 || address.path().components()[0] != "aeLocalTable")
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

OFCondition SomiAeLocalManager::allocTransportLayer(
    const somi::net::Address& address, somi::net::Address& transportAddress, std::shared_ptr<somi::net::Layer>& transportLayer)
{
    // адрес по которому мы будем идентифицировать настройки транспортного уровня (TCP, TCP/TLS)
    somi::net::Address find_addr = address;
    if (!find_addr.path().defined())
    {
        // AE Title явным образом не задан, поэтому ставим в этом поле критерий "любой" ('*')
        // это необходимо сделать так как на одном TCP порту могут находиться несколько DICOM устройств
        // и их транспортные настройки должны быть консолидированы до одной записи
        find_addr.aetitle("*");
    }

    if (find_addr.scheme().typeof() == somi::net::Scheme::Type::tcp
        || find_addr.scheme().typeof() == somi::net::Scheme::Type::unix)
    {
        // имя схемы передачи данных == tcp/unix что означает - вызывающий сам не знает точную схему, заменяем на "любая"
        find_addr.scheme(somi::net::Scheme::Type::any);
    }

    // проверяем, вдруг уже запись есть в кэше?
    if (m_tlayer_cache.get(find_addr,
            [&find_addr, &transportAddress, &transportLayer](const auto& value)
            {
                // да, есть, возвращаем
                transportAddress = find_addr;
                // присваиваем транспортному адресу схему реального устройства
                if (value.second.tScheme.isAddress())
                    transportAddress.scheme(value.second.tScheme);
                transportLayer = value.second.tLayer;
            }))
        return EC_Normal;

    index_type entry_index;
    entry_type entry_record;

    if (!findEntry(find_addr,
            [&entry_index, &entry_record](const auto& index, const auto& entry) -> void
            {
                // копируем данные записи
                entry_index = index;
                entry_record = entry;
            }))
        return EC_ItemNotFound;

    _somiVLOG_DEBUG("Create Transport Layer cache entry %s based on record %s (%s)",
        find_addr.toString().c_str(),
        std::to_string(entry_index).c_str(),
        entry_record.address.toString().c_str());

    transportAddress = find_addr;
    if (entry_record.address.scheme().isAddress())
        transportAddress.scheme(entry_record.address.scheme());

    if (!entry_record.address.isSecure())
    {
        // создаем TCP версию объекта
        std::shared_ptr<somi::net::Layer> tLayer = std::make_shared<somi::net::Layer>();
        if (tLayer.get() == nullptr)
            return EC_MemoryExhausted;

        transportLayer = tLayer;

        // добавляем в кэш
        m_tlayer_cache.set(find_addr,
            std::make_pair(entry_index, _SomiAeLocalTransport{ getUpTimeSeconds(), tLayer, entry_record.address.scheme() }),
            [this](const auto& key, const auto& value)
            {
                // может помочь с настройкой размера кэша
                _somiVLOG_DEBUG(
                    "Transport layer cache item %s:%s removed", key.toString().c_str(), std::to_string(value.first).c_str());
            });

        return EC_Normal;
    }

    // TLS
    std::shared_ptr<somi::net::LayerSSL> tLayer = std::make_shared<somi::net::LayerSSL>(NET_ACCEPTOR, nullptr, false);
    if (tLayer.get() == nullptr)
        return EC_MemoryExhausted;

    // инициализируем структуру описывающую профиль настроек TLS соединений
    somi::net::TLSConnectionProfile tls_layer_profile(
        SomiAeLocalManager::tlsProfile(entry_record.secureTransportConnectionProfile),
        SomiAeLocalManager::certVerification(entry_record.certVerification));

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
                    _somiVLOG_WARN("Certificate %s added as authorized for service %s",
                        c.fingerprint.c_str(),
                        transportAddress.toString().c_str());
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
    m_tlayer_cache.set(find_addr,
        std::make_pair(
            entry_index, _SomiAeLocalTransport{ getUpTimeSeconds(), std::move(tLayer), entry_record.address.scheme() }),
        [this](const auto& key, const auto& value)
        {
            // может помочь с настройкой размера кэша
            _somiVLOG_DEBUG(
                "Transport layer cache item %s:%s removed", key.toString().c_str(), std::to_string(value.first).c_str());
        });

    return EC_Normal;
}

OFCondition SomiAeLocalManager::getServiceConfiguration(const somi::net::Address& address, unsigned int& maxReceivePDULength)
{
    // адрес по которому мы будем идентифицировать настройки DICOM Net
    somi::net::Address find_addr = address;
    if (!find_addr.path().defined())
    {
        // если AE Title еще не известен выключаем фильтрацию по нему
        find_addr.aetitle("*");
    }

    // проверяем, вдруг уже запись есть в кэше?
    if (m_config_cache.get(find_addr,
            [&maxReceivePDULength](const auto& value)
            {
                // да, есть, возвращаем
                maxReceivePDULength = value.second.maxReceivePDULength;
            }))
        return EC_Normal;

    index_type entry_index;
    somi::net::Address entry_addr;

    if (!findEntry(find_addr,
            [&entry_index, &entry_addr, &maxReceivePDULength](const auto& index, const auto& entry) -> void
            {
                // копируем только то что нужно
                entry_index = index;
                entry_addr = entry.address;
                maxReceivePDULength = entry.pduSize;
            }))
        return EC_ItemNotFound;

    _somiVLOG_DEBUG("Create DICOM Net configuration cache entry %s based on record %s (%s)",
        find_addr.toString().c_str(),
        std::to_string(entry_index).c_str(),
        entry_addr.toString().c_str());

    // добавляем в кэш
    m_config_cache.set(find_addr,
        std::make_pair(entry_index, _SomiAeLocalConfig{ getUpTimeSeconds(), maxReceivePDULength }),
        [this](const auto& key, const auto& value)
        {
            // может помочь с настройкой размера кэша
            _somiVLOG_DEBUG("Config cache item %s:%s removed", key.toString().c_str(), std::to_string(value.first).c_str());
        });

    return EC_Normal;
}

OFCondition SomiAeLocalManager::updateStatusMessage(const index_type& index, const std::string& msg, bool failed)
{
    return m_table.update(index,
        [&msg, failed]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
        {
            if (failed)
            {
                entry.state = somi::props::AeLocalEntry::State::kFAIL;
            }
            else
            {
                entry.state
                    = entry.enabled ? somi::props::AeLocalEntry::State::kLISTEN : somi::props::AeLocalEntry::State::kINACTIVE;
            }
            entry.status = msg;

            using EntryType = std::remove_cvref_t<decltype(entry)>;
            change_mask.set(EntryType::FieldIndex::Status);
            change_mask.set(EntryType::FieldIndex::State);
            return true;
        });
}

void SomiAeLocalManager::updateDICOMSent(const index_type& index, unsigned long studies, unsigned long images)
{
    if (studies || images)
        m_table.update(index,
            [studies, images]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
            {
                using EntryType = std::remove_cvref_t<decltype(entry)>;
                somi::props::add_and_track(
                    EntryType::Fields::ImagesSent, entry, static_cast<unsigned int>(images), change_mask);
                somi::props::add_and_track(
                    EntryType::Fields::StudiesSent, entry, static_cast<unsigned int>(studies), change_mask);
                return true;
            });
}

void SomiAeLocalManager::updateDICOMReceived(const index_type& index, unsigned long studies, unsigned long images)
{
    if (studies || images)
        m_table.update(index,
            [studies, images]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
            {
                using EntryType = std::remove_cvref_t<decltype(entry)>;
                somi::props::add_and_track(
                    EntryType::Fields::ImagesReceived, entry, static_cast<unsigned int>(images), change_mask);
                somi::props::add_and_track(
                    EntryType::Fields::StudiesReceived, entry, static_cast<unsigned int>(studies), change_mask);
                return true;
            });
}

void SomiAeLocalManager::updateTableNetworkStatistic(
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

DcmTLSSecurityProfile SomiAeLocalManager::tlsProfile(somi::props::AeLocalEntry::SecureTransportConnectionProfile value)
{
    switch (value)
    {
        case somi::props::AeLocalEntry::SecureTransportConnectionProfile::kNONE:
            return TSP_Profile_None;
        case somi::props::AeLocalEntry::SecureTransportConnectionProfile::kBASIC:
            return TSP_Profile_Basic;
        case somi::props::AeLocalEntry::SecureTransportConnectionProfile::kAES:
            return TSP_Profile_AES;
        case somi::props::AeLocalEntry::SecureTransportConnectionProfile::kBCP_195_EXT:
            return TSP_Profile_BCP195_Extended;
        case somi::props::AeLocalEntry::SecureTransportConnectionProfile::kBCP_195_ND:
            return TSP_Profile_BCP195_ND;
        case somi::props::AeLocalEntry::SecureTransportConnectionProfile::kBCP_195_RFC_8996_MOD:
            return TSP_Profile_BCP_195_RFC_8996_Modified;
        case somi::props::AeLocalEntry::SecureTransportConnectionProfile::kBCP_195_RFC_8996:
            return TSP_Profile_BCP_195_RFC_8996;
        case somi::props::AeLocalEntry::SecureTransportConnectionProfile::kBCP_195:
            return TSP_Profile_BCP195;
    }
    return TSP_Profile_BCP195;
}

DcmCertificateVerification SomiAeLocalManager::certVerification(somi::props::AeLocalEntry::CertVerification value)
{
    switch (value)
    {
        case somi::props::AeLocalEntry::CertVerification::kIgnoreCertificate:
            return DCV_ignoreCertificate;
        case somi::props::AeLocalEntry::CertVerification::kCheckCertificate:
            return DCV_checkCertificate;
        case somi::props::AeLocalEntry::CertVerification::kRequireCertificate:
            return DCV_requireCertificate;
    }
    return DCV_requireCertificate;
}

enum_somiLogLevel SomiAeLocalManager::logLevel(somi::props::AeLocalEntry::LogLevel value)
{
    switch (value)
    {
        case somi::props::AeLocalEntry::LogLevel::kDefault:
            return DELL_default;
        case somi::props::AeLocalEntry::LogLevel::kNone:
            return DELL_none;
        case somi::props::AeLocalEntry::LogLevel::kError:
            return DELL_error;
        case somi::props::AeLocalEntry::LogLevel::kWarning:
            return DELL_warning;
        case somi::props::AeLocalEntry::LogLevel::kNotification:
            return DELL_notice;
        case somi::props::AeLocalEntry::LogLevel::kInformational:
            return DELL_informational;
        case somi::props::AeLocalEntry::LogLevel::kDebug:
            return DELL_debug;
    }
    return DELL_default;
}
