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

#include <somi/hl7service.h>
#include <somi/globals.h>
#include <somi/global_logfactory.h>
#include <somi/certificates.h>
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
#include <somi/properties/hl7servicetable.h>
#include <somi/properties/index.h>
#include <algorithm>
#include <ctime>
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

SomiHl7ServiceManager::SomiHl7ServiceManager(somi::props::Hl7ServiceTable& table)
: TableManager<somi::props::Hl7ServiceTable>(table)
, SomiLogger(getLogStorageFactory(), SOMI_HL7_LOG)
, m_tlayer_cache(MAX_SIZE_TRANSPORT_LAYER_CACHE)
{
}

SomiHl7ServiceManager::~SomiHl7ServiceManager()
{
}

bool SomiHl7ServiceManager::open()
{
    return true;
}

bool SomiHl7ServiceManager::findEntry(
    const somi::net::Address& address, std::function<void(const index_type& index, const entry_type& entry)> reader)
{
    if (address.scheme().typeof() == somi::net::Scheme::Type::config)
    {
        // we wait for config:///hl7ServiceTable/[index]

        if (address.path().components().size() != 2 || address.path().components()[0] != "hl7ServiceTable")
            return false;

        std::string index = address.path().components()[1];

        try
        {
            return m_table
                .get(std::stoul(index),
                    [&reader](const auto& idx, const auto& e)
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

    // первый этап - ищем запись с адресом имеющим такую же полноту указания атрибутов
    // например если у искомого адреса есть нормальный адрес хоста (не *) то мы подбираем из записей
    // с таким же состоянием этого атрибута
    // пример: ищем по адресу hl7://172.16.1.10:1040, есть две записи
    // (1) hl7://*:1040
    // (2) hl7://172.16.1.10:1040
    // будет выбрана запись (2)
    if (address.host().defined() || address.port().defined())
    {
        m_table.getEach(
            [&reader, &address, &entry_found](const auto& idx, const entry_type& e) -> bool
            {
                if ((address.scheme().defined() && !e.address.scheme().defined())
                    || !e.address.scheme().matches(address.scheme()))
                    return true;
                if ((address.host().defined() && !e.address.host().defined()) || !e.address.host().matches(address.host()))
                    return true;
                if ((address.port().defined() && !e.address.port().defined()) || !e.address.port().matches(address.port()))
                    return true;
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

            entry_found = true;
            if (reader)
                reader(idx, e);
            // конец поиска
            return false;
        });

    if (entry_found)
        return true;

    return false;
}

OFCondition SomiHl7ServiceManager::allocTransportLayer(
    const somi::net::Address& address, somi::net::Address& transportAddress, std::shared_ptr<somi::net::Layer>& transportLayer)
{
    // адрес по которому мы будем идентифицировать настройки транспортного уровня (TCP, TCP/TLS)
    somi::net::Address find_addr = address;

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
            std::make_pair(entry_index, _SomiHl7ServiceTransport{ getUpTimeSeconds(), tLayer, entry_record.address.scheme() }),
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
        SomiHl7ServiceManager::tlsProfile(entry_record.secureTransportConnectionProfile),
        SomiHl7ServiceManager::certVerification(entry_record.certVerification));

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
            return cond;

        cond = getCertificateManager()->getKeyByFingerprint(entry_record.certificate, tls_layer_profile.privatekey);
        if (cond.bad())
            return cond;
    }

    // для контроля отсутствия дубликатов в списках доверенных
    std::unordered_set<std::string> added_certs;

    // загружаем доверенные сертификаты удалённых устройств и связанные с ними цепочки
    for (const auto& tcert_id : entry_record.trustedCerts)
    {
        std::vector<somi::access::CertificateManager::ChainNode> chain;
        cond = getCertificateManager()->getCertificateChain(tcert_id, chain);
        if (cond.bad())
            return cond;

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
                    return cond;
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
        return cond;

    transportLayer = tLayer;

    // добавляем ссылку на экземпляр транспортного класса в кэш
    m_tlayer_cache.set(find_addr,
        std::make_pair(
            entry_index, _SomiHl7ServiceTransport{ getUpTimeSeconds(), std::move(tLayer), entry_record.address.scheme() }),
        [this](const auto& key, const auto& value)
        {
            // может помочь с настройкой размера кэша
            _somiVLOG_DEBUG(
                "Transport layer cache item %s:%s removed", key.toString().c_str(), std::to_string(value.first).c_str());
        });

    return EC_Normal;
}

somi::net::Addresses SomiHl7ServiceManager::resolve(const somi::net::Address& address) const
{
    somi::net::Addresses ra;

    if (address.scheme().typeof() == somi::net::Scheme::Type::config)
    {
        // we wait for config:///hl7ServiceTable/[index] or config://hl7ServiceTable/#tag

        if (address.path().components().size() != 2 || address.path().components()[0] != "hl7ServiceTable")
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

OFCondition SomiHl7ServiceManager::updateStatusMessage(const index_type& index, std::string msg, bool failed)
{
    return m_table.update(index,
        [&msg, failed]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
        {
            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.state = failed ? somi::props::Hl7ServiceEntry::State::kFAILED : somi::props::Hl7ServiceEntry::State::kOK;
            change_mask.set(EntryType::FieldIndex::State);
            entry.status = msg;
            change_mask.set(EntryType::FieldIndex::Status);
            return true;
        });
}

void SomiHl7ServiceManager::updateTableNetworkStatistic(unsigned long index,
    uint64_t received,
    uint64_t receive_time,
    uint64_t sent,
    [[maybe_unused]] uint64_t sent_orig,
    uint64_t transmit_time)
{
    m_table.update(index,
        [=]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
        {
            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.transmitTime += transmit_time;
            change_mask.set(EntryType::FieldIndex::TransmitTime);
            entry.receiveTime += receive_time;
            change_mask.set(EntryType::FieldIndex::ReceiveTime);
            entry.bytesReceived += received;
            change_mask.set(EntryType::FieldIndex::BytesReceived);
            entry.bytesSent += sent;
            change_mask.set(EntryType::FieldIndex::BytesSent);
            // entry.hl7RemoteBytesOriginated += sent_orig;
            return true;
        });
}

void SomiHl7ServiceManager::updateHL7Received(const index_type& index,
    bool request_processed,
    unsigned int received_messages,
    [[maybe_unused]] unsigned int processed_messages,
    [[maybe_unused]] unsigned int failed_messages)
{
    m_table.update(index,
        [=]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
        {
            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.inRequests++;
            change_mask.set(EntryType::FieldIndex::InRequests);
            entry.messagesReceived += received_messages;
            change_mask.set(EntryType::FieldIndex::MessagesReceived);

            std::time_t t = std::time(nullptr);
            entry.lastInRequestDate = t;
            change_mask.set(EntryType::FieldIndex::LastInRequestDate);

            if (!request_processed)
            {
                entry.inErrors++;
                change_mask.set(EntryType::FieldIndex::InErrors);
                entry.lastInErrorDate = t;
                change_mask.set(EntryType::FieldIndex::LastInErrorDate);
            }
            return true;
        });
}

enum_somiLogLevel SomiHl7ServiceManager::logLevel(somi::props::Hl7ServiceEntry::LogLevel value)
{
    switch (value)
    {
        case somi::props::Hl7ServiceEntry::LogLevel::kDefault:
            return DELL_default;
        case somi::props::Hl7ServiceEntry::LogLevel::kNone:
            return DELL_none;
        case somi::props::Hl7ServiceEntry::LogLevel::kError:
            return DELL_error;
        case somi::props::Hl7ServiceEntry::LogLevel::kWarning:
            return DELL_warning;
        case somi::props::Hl7ServiceEntry::LogLevel::kNotification:
            return DELL_notice;
        case somi::props::Hl7ServiceEntry::LogLevel::kInformational:
            return DELL_informational;
        case somi::props::Hl7ServiceEntry::LogLevel::kDebug:
            return DELL_debug;
    }
    return DELL_default;
}

DcmTLSSecurityProfile SomiHl7ServiceManager::tlsProfile(somi::props::Hl7ServiceEntry::SecureTransportConnectionProfile value)
{
    switch (value)
    {
        case somi::props::Hl7ServiceEntry::SecureTransportConnectionProfile::kNONE:
            return TSP_Profile_None;
        case somi::props::Hl7ServiceEntry::SecureTransportConnectionProfile::kBASIC:
            return TSP_Profile_Basic;
        case somi::props::Hl7ServiceEntry::SecureTransportConnectionProfile::kAES:
            return TSP_Profile_AES;
        case somi::props::Hl7ServiceEntry::SecureTransportConnectionProfile::kBCP_195_EXT:
            return TSP_Profile_BCP195_Extended;
        case somi::props::Hl7ServiceEntry::SecureTransportConnectionProfile::kBCP_195_ND:
            return TSP_Profile_BCP195_ND;
        case somi::props::Hl7ServiceEntry::SecureTransportConnectionProfile::kBCP_195_RFC_8996_MOD:
            return TSP_Profile_BCP_195_RFC_8996_Modified;
        case somi::props::Hl7ServiceEntry::SecureTransportConnectionProfile::kBCP_195_RFC_8996:
            return TSP_Profile_BCP_195_RFC_8996;
        case somi::props::Hl7ServiceEntry::SecureTransportConnectionProfile::kBCP_195:
            return TSP_Profile_BCP195;
    }
    return TSP_Profile_BCP195;
}

DcmCertificateVerification SomiHl7ServiceManager::certVerification(somi::props::Hl7ServiceEntry::CertVerification value)
{
    switch (value)
    {
        case somi::props::Hl7ServiceEntry::CertVerification::kIgnoreCertificate:
            return DCV_ignoreCertificate;
        case somi::props::Hl7ServiceEntry::CertVerification::kCheckCertificate:
            return DCV_checkCertificate;
        case somi::props::Hl7ServiceEntry::CertVerification::kRequireCertificate:
            return DCV_requireCertificate;
    }
    return DCV_requireCertificate;
}
