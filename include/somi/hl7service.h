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

#ifndef NSSOMI_HL7_LOCAL_DEVICES_H
#define NSSOMI_HL7_LOCAL_DEVICES_H

#include <somi/lru.h>
#include <somi/net/address.h>
#include <somi/statistics.h>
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
                              public SomiNetworkTableStatistics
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

    somi::net::Addresses resolve(const somi::net::Address& address) const override;

    OFCondition updateStatusMessage(const index_type& index, std::string msg, bool failed);

    void updateTableNetworkStatistics(unsigned int entry_index,
        int64_t received,
        int64_t receive_time,
        int64_t sent,
        int64_t sent_orig,
        int64_t transmit_time) override;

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