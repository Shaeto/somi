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

#ifndef NSSOMI_HL7_REMOTE_DEVICES_H
#define NSSOMI_HL7_REMOTE_DEVICES_H

#include <somi/net/address.h>
#include <somi/logfactory.h>
#include <somi/statistics.h>
#include <somi/properties.h>
#include <somi/properties/hl7remotetable.h>

#include <dcmtk/dcmtls/tlslayer.h>

class SomiHL7RemoteManager : public somi::TableManager<somi::props::Hl7RemoteTable>,
                             public SomiLogger,
                             public somi::net::AddressResolver,
                             public SomiNetworkTableStatistics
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

    somi::net::Addresses resolve(const somi::net::Address& address) const override;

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

protected:
};

#endif /* NSSOMI_HL7_REMOTE_DEVICES_H */