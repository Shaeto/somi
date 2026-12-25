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

#ifndef NSSOMI_DICOM_REMOTE_DEVICES_H
#define NSSOMI_DICOM_REMOTE_DEVICES_H

#include <somi/lru.h>
#include <somi/logfactory.h>
#include <somi/net/statistic.h>

#include <somi/dicom/scu.h>

#include <somi/properties.h>
#include <somi/properties/aeremotetable.h>

#include <somi/net/layer.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/dcmtls/tlsciphr.h>

class SomiAeRemoteManager : public somi::TableManager<somi::props::AeRemoteTable>,
                            public SomiLogger,
                            public somi::net::AddressResolver,
                            public somi::net::TableStatistic
{
public:
    enum MatchType
    {
        /// addresses full match
        kFull,
        /// any record with the same DICOM AE title
        kAnySchemaSameAE,
        /// record with the same AE title and same TCP port OR same tcp host
        kAnySchemaSameAE_HostOrPort
    };

public:
    SomiAeRemoteManager(somi::props::AeRemoteTable& table);

    ~SomiAeRemoteManager() override;

    bool open();

    void close();

    bool getEntryByUID(
        const std::string& uid, const std::function<void(const index_type& index, const entry_type& entry)>& reader) const;

    bool findEntry(MatchType match_type,
        const somi::net::Address& address,
        const std::function<void(const index_type& index, const entry_type& entry)>& reader) const;

    bool updateEntry(const somi::net::Address& address,
        const std::function<bool(const index_type&, entry_type&, typename entry_type::ChangeMask&)>& updater);

    bool entryExists(const somi::net::Address& address) const;

    OFCondition set_aeRemoteLastCheckConnectionStatus(
        index_type index, somi::props::AeRemoteEntry::LastCheckConnectionStatus status);

    OFCondition report_aeRemoteLastCheckConnectionStatus(
        index_type index, somi::props::AeRemoteEntry::LastCheckConnectionStatus status);

    size_t monitoringList(std::map<index_type, unsigned int>& list) const;

    OFCondition openSCU(MatchType match_type,
        somi::net::Address callingAddress,
        somi::net::Address calledAddress,
        std::unique_ptr<somi::dicom::scu>& scu,
        unsigned int timeout);

    OFCondition openSCU(somi::net::Address callingAddress,
        index_type calledIndex,
        std::unique_ptr<somi::dicom::scu>& scu,
        unsigned int timeout);

    OFCondition openSCU(T_ASC_Association* assoc, bool acceptor, std::unique_ptr<somi::dicom::scu>& scu) const;

    static DcmTLSSecurityProfile tlsProfile(somi::props::AeRemoteEntry::SecureTransportConnectionProfile value);
    static DcmCertificateVerification certVerification(somi::props::AeRemoteEntry::CertVerification value);
    static enum_somiLogLevel logLevel(somi::props::AeRemoteEntry::LogLevel value);
    static std::string entryName(const index_type& index, const entry_type& entry);

    using somi::net::AddressResolver::resolve;
    somi::net::Addresses resolve(const somi::net::Address& address) const override;

    void updateDICOMSent(const index_type& index, unsigned long studies, unsigned long images);

    void updateDICOMReceived(const index_type& index, unsigned long studies, unsigned long images);

    void updateTableNetworkStatistic(unsigned long index,
        uint64_t received,
        uint64_t receive_time,
        uint64_t sent,
        uint64_t sent_orig,
        uint64_t transmit_time) override;

protected:
    /** доступ до объекта транспортного уровня соответствующего настройкам искомого удаленного DICOM сетевого устройства
     *  @param address - адрес удаленного устройства
     *  @param[out] transportLayer - указатель на объект транспортного уровня
     *  @return EC_Normal если успех или код ошибки
     */
    OFCondition allocTransportLayer(const somi::net::Address& address, std::shared_ptr<somi::net::Layer>& transportLayer);

    /** получить параметры конфигурации удалённого DICOM Net устройства
     *  @param address - адрес удалённого сервиса
     *  @param[out] connectTimeout - таймаут для соединения с сервисом
     *  @param[out] transferTimeout - таймаут для передачи данных
     *  @param[out] maxSendPDULength - максимальный размер PDU который может принять сервис
     *  @return EC_Normal если успех или код ошибки
     */
    OFCondition getRemoteConfiguration(const somi::net::Address& address,
        unsigned int& connectTimeout,
        unsigned int& transferTimeout,
        unsigned int& maxSendPDULength);

private:
    bool m_opened;

    struct _SomiAeRemoteTransport
    {
        // время создания структуры
        uint64_t created;
        // указатель на объект сетевой конфигурации соединений клиента
        std::shared_ptr<somi::net::Layer> tLayer;
    };
    // MT-безопасный кэш инициализированных классов транспортного уровня
    somi::LRUCache<somi::net::Address,
        std::pair<std::optional<typename somi::props::AeRemoteTable::index_type>, _SomiAeRemoteTransport>,
        true>
        m_tlayer_cache;

    struct _SomiAeRemoteConfig
    {
        // время создания структуры
        uint64_t created;
        // таймаут для соединения, секунд
        unsigned int connectTimeout;
        // таймаут для соединения, секунд
        unsigned int transferTimeout;
        // максимально допустимый размер DICOM PDU для устройства, байт
        unsigned int maxSendPDULength;
    };
    // MT-безопасный кэш некоторых параметров удалённых устройств
    somi::LRUCache<somi::net::Address,
        std::pair<std::optional<typename somi::props::AeRemoteTable::index_type>, _SomiAeRemoteConfig>,
        true>
        m_config_cache;
};

#endif /* NSSOMI_DICOM_REMOTE_DEVICES_H */