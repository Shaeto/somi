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

#ifndef NSSOMI_HL7_LOCAL_DEVICES_H
#define NSSOMI_HL7_LOCAL_DEVICES_H

#include <somi/lru.h>
#include <somi/net/address.h>
#include <somi/net/statistic.h>
#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/hl7servicetable.h>
#include <somi/net/layer.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/dcmtls/tlsciphr.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/properties/hl7serviceentry.h>
#include <functional>
#include <iterator>
#include <memory>
#include <string>

class SomiHl7ServiceManager : public somi::TableManager<somi::props::Hl7ServiceTable>,
                              public SomiLogger,
                              public somi::net::AddressResolver,
                              public somi::net::TableStatistic
{
public:
    SomiHl7ServiceManager(somi::props::Hl7ServiceTable& table);

    ~SomiHl7ServiceManager() override;

    bool open();

    bool findEntry(
        const somi::net::Address& address, std::function<void(const index_type& index, const entry_type& entry)> reader);

    /** доступ до объекта транспортного уровня соответствующего настройкам искомого локального HL7 TCP сервиса
     *  @param address - адрес локального сервиса
     *  @param[out] transportAddress - адрес транспортного канала
     *  @param[out] transportLayer - указатель на объект транспортного уровня
     *  @return EC_Normal если успех или код ошибки
     */
    OFCondition allocTransportLayer(const somi::net::Address& address,
        somi::net::Address& transportAddress,
        std::shared_ptr<somi::net::Layer>& transportLayer);

    using somi::net::AddressResolver::resolve;
    somi::net::Addresses resolve(const somi::net::Address& address) const override;

    OFCondition updateStatusMessage(const index_type& index, std::string msg, bool failed);

    void updateTableNetworkStatistic(unsigned int entry_index,
        uint64_t received,
        uint64_t receive_time,
        uint64_t sent,
        uint64_t sent_orig,
        uint64_t transmit_time) override;

    void updateHL7Received(const index_type& index,
        bool request_processed,
        unsigned int received_messages,
        unsigned int processed_messages,
        unsigned int failed_messages);

    static enum_somiLogLevel logLevel(somi::props::Hl7ServiceEntry::LogLevel value);
    static DcmTLSSecurityProfile tlsProfile(somi::props::Hl7ServiceEntry::SecureTransportConnectionProfile value);
    static DcmCertificateVerification certVerification(somi::props::Hl7ServiceEntry::CertVerification value);

private:
    struct _SomiHl7ServiceTransport
    {
        // время создания структуры
        uint64_t created;
        // указатель на объект сетевой конфигурации соединений сервиса
        std::shared_ptr<somi::net::Layer> tLayer;
        // название схемы сервиса
        somi::net::Scheme tScheme;
    };
    // MT-безопасный кэш инициализированных транспортных конфигураций
    somi::LRUCache<somi::net::Address,
        std::pair<typename somi::props::Hl7ServiceTable::index_type, _SomiHl7ServiceTransport>,
        true>
        m_tlayer_cache;
};

#endif  // NSSOMI_HL7_LOCAL_DEVICES_H