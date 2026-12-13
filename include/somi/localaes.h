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

#ifndef NSSOMI_DICOM_LOCAL_DEVICES_H
#define NSSOMI_DICOM_LOCAL_DEVICES_H

#include <somi/lru.h>
#include <somi/net/address.h>
#include <somi/net/statistic.h>
#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/aelocaltable.h>
#include <somi/net/layer.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/dcmtls/tlsciphr.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/properties/aelocalentry.h>
#include <memory>
#include <functional>
#include <iterator>
#include <string>

class SomiAeLocalManager : public somi::TableManager<somi::props::AeLocalTable>,
                           public SomiLogger,
                           public somi::net::AddressResolver,
                           public somi::net::TableStatistic
{
public:
    SomiAeLocalManager(somi::props::AeLocalTable& table);

    ~SomiAeLocalManager() override;

    bool open();

    void close();

    bool findEntry(const somi::net::Address& address, std::function<void(const index_type&, const entry_type&)> reader) const;

    bool updateEntry(const somi::net::Address& address,
        std::function<bool(const index_type&, entry_type&, typename entry_type::ChangeMask&)> updater);

    using somi::net::AddressResolver::resolve;
    somi::net::Addresses resolve(const somi::net::Address& address) const override;

    /** доступ до объекта транспортного уровня соответствующего настройкам искомого локального DICOM TCP сервиса
     *  @param address - адрес локального сервиса
     *  @param[out] transportAddress - адрес транспортного канала
     *  @param[out] transportLayer - указатель на объект транспортного уровня
     *  @return EC_Normal если успех или код ошибки
     */
    OFCondition allocTransportLayer(const somi::net::Address& address,
        somi::net::Address& transportAddress,
        std::shared_ptr<somi::net::Layer>& transportLayer);

    /** получить параметры конфигурации DICOM Net устройства
     *  @param address - адрес локального сервиса
     *  @param[out] maxReceivePDULength - максимальный размер PDU который может принять сервис
     *  @return EC_Normal если успех или код ошибки
     */
    OFCondition getServiceConfiguration(const somi::net::Address& address, unsigned int& maxReceivePDULength);

    static DcmTLSSecurityProfile tlsProfile(somi::props::AeLocalEntry::SecureTransportConnectionProfile value);
    static DcmCertificateVerification certVerification(somi::props::AeLocalEntry::CertVerification value);
    static enum_somiLogLevel logLevel(somi::props::AeLocalEntry::LogLevel value);

    OFCondition updateStatusMessage(const index_type& index, const std::string& msg, bool failed);

    void updateDICOMSent(const index_type& index, unsigned int studies, unsigned int images);

    void updateDICOMReceived(const index_type& index, unsigned int studies, unsigned int images);

    void updateTableNetworkStatistic(unsigned int entry_index,
        uint64_t received,
        uint64_t receive_time,
        uint64_t sent,
        uint64_t sent_orig,
        uint64_t transmit_time) override;

private:
    bool m_opened;

    struct _SomiAeLocalTransport
    {
        // время создания структуры
        uint64_t created;
        // указатель на объект сетевой конфигурации соединений сервиса
        std::shared_ptr<somi::net::Layer> tLayer;
        // название схемы сервиса
        somi::net::Scheme tScheme;
    };
    // MT-безопасный кэш инициализированных классов транспортного уровня
    somi::LRUCache<somi::net::Address, std::pair<typename somi::props::AeLocalTable::index_type, _SomiAeLocalTransport>, true>
        m_tlayer_cache;

    struct _SomiAeLocalConfig
    {
        // время создания структуры
        uint64_t created;
        unsigned int maxReceivePDULength;
    };
    // MT-безопасный кэш некоторых параметров сервисных классов
    somi::LRUCache<somi::net::Address, std::pair<typename somi::props::AeLocalTable::index_type, _SomiAeLocalConfig>, true>
        m_config_cache;
};

#endif  // NSSOMI_DICOM_LOCAL_DEVICES_H