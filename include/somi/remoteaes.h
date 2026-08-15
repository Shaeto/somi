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

#ifndef NSSOMI_DICOM_REMOTE_DEVICES_H
#define NSSOMI_DICOM_REMOTE_DEVICES_H

#include <somi/logfactory.h>
#include <somi/statistics.h>

#include <somi/dicom/scu.h>

#include <somi/properties.h>
#include <somi/properties/aeremotetable.h>

#include <dcmtk/dcmtls/tlslayer.h>

class SomiAeRemoteManager : public somi::TableManager<somi::props::AeRemoteTable>,
                            public SomiLogger,
                            public somi::net::AddressResolver,
                            public SomiNetworkTableStatistics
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

    bool getEntryByUID(
        const std::string& uid, std::function<void(const index_type& index, const entry_type& entry)> reader) const;

    bool findEntry(MatchType match_type,
        const somi::net::Address& address,
        std::function<void(const index_type& index, const entry_type& entry)> reader) const;

    bool updateEntry(
        const somi::net::Address& address, std::function<bool(const index_type& index, entry_type& entry)> updater);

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
        unsigned int timeout) const;

    OFCondition openSCU(somi::net::Address callingAddress,
        index_type calledIndex,
        std::unique_ptr<somi::dicom::scu>& scu,
        unsigned int timeout) const;

    OFCondition openSCU(T_ASC_Association* assoc, bool acceptor, std::unique_ptr<somi::dicom::scu>& scu) const;

    static DcmTLSSecurityProfile tlsProfile(somi::props::AeRemoteEntry::SecureTransportConnectionProfile value);
    static DcmCertificateVerification certVerification(somi::props::AeRemoteEntry::CertVerification value);
    static enum_somiLogLevel logLevel(somi::props::AeRemoteEntry::LogLevel value);
    static std::string entryName(const index_type& index, const entry_type& entry);

    somi::net::Addresses resolve(const somi::net::Address& address) const override;

    void updateDICOMSent(const index_type& index, unsigned int studies, unsigned int images);

    void updateDICOMReceived(const index_type& index, unsigned int studies, unsigned int images);

    void updateTableNetworkStatistics(unsigned int entry_index,
        int64_t received,
        int64_t receive_time,
        int64_t sent,
        int64_t sent_orig,
        int64_t transmit_time) override;

protected:
};

#endif /* NSSOMI_DICOM_REMOTE_DEVICES_H */