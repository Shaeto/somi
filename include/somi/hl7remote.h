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

#ifndef NSSOMI_HL7_REMOTE_DEVICES_H
#define NSSOMI_HL7_REMOTE_DEVICES_H

#include <somi/net/address.h>
#include <somi/logfactory.h>
#include <somi/net/statistic.h>
#include <somi/properties.h>
#include <somi/properties/hl7remotetable.h>

#include <dcmtk/dcmtls/tlslayer.h>

class SomiHL7RemoteManager : public somi::TableManager<somi::props::Hl7RemoteTable>,
                             public SomiLogger,
                             public somi::net::AddressResolver,
                             public somi::net::TableStatistic
{
public:
    SomiHL7RemoteManager(somi::props::Hl7RemoteTable& table);
    ~SomiHL7RemoteManager() override;

    bool open();

    bool findEntry(
        const somi::net::Address& address, std::function<void(const index_type& index, const entry_type& entry)> reader) const;

    static enum_somiLogLevel logLevel(somi::props::Hl7RemoteEntry::LogLevel value);
    static std::string entryName(const index_type& index, const entry_type& entry);

    static DcmTLSSecurityProfile tlsProfile(somi::props::Hl7RemoteEntry::SecureTransportConnectionProfile value);
    static DcmCertificateVerification certVerification(somi::props::Hl7RemoteEntry::CertVerification value);

    using somi::net::AddressResolver::resolve;
    somi::net::Addresses resolve(const somi::net::Address& address) const override;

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

protected:
};

#endif /* NSSOMI_HL7_REMOTE_DEVICES_H */