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

#include <somi/hl7remote.h>
#include <dcmtk/dcmtls/tlsciphr.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/properties.h>
#include <somi/properties/hl7remoteentry.h>
#include <somi/properties/hl7remotetable.h>
#include <somi/properties/index.h>
#include <algorithm>
#include <ctime>
#include <exception>
#include <functional>
#include <map>
#include <string>
#include <vector>

// deHL7RemoteManager
SomiHL7RemoteManager::SomiHL7RemoteManager(somi::props::Hl7RemoteTable& table)
: TableManager<somi::props::Hl7RemoteTable>(table)
, SomiLogger(getLogStorageFactory(), SOMI_HL7_LOG)
{
}

SomiHL7RemoteManager::~SomiHL7RemoteManager(void)
{
}

bool SomiHL7RemoteManager::open(void)
{
    return true;
}

bool SomiHL7RemoteManager::findEntry(
    const somi::net::Address& address, std::function<void(const index_type& index, const entry_type& entry)> reader) const
{
    if (address.scheme().typeof() == somi::net::Scheme::Type::config)
    {
        // we wait for config:///hl7RemoteTable/[index]

        if (address.path().components().size() != 2 || address.path().components()[0] != "hl7RemoteTable")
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

    bool found_entry = false;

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

    return found_entry;
}

somi::net::Addresses SomiHL7RemoteManager::resolve(const somi::net::Address& address) const
{
    somi::net::Addresses ra;

    if (address.scheme().typeof() == somi::net::Scheme::Type::config)
    {
        // we wait for config:///hl7RemoteTable/[index] or config://hl7RemoteTable/#tag

        if (address.path().components().size() != 2 || address.path().components()[0] != "hl7RemoteTable")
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

void SomiHL7RemoteManager::updateTableNetworkStatistic(unsigned long index,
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

void SomiHL7RemoteManager::updateHL7Received(const index_type& index,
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
enum_somiLogLevel SomiHL7RemoteManager::logLevel(somi::props::Hl7RemoteEntry::LogLevel value)
{
    switch (value)
    {
        case somi::props::Hl7RemoteEntry::LogLevel::kDefault:
            return DELL_default;
        case somi::props::Hl7RemoteEntry::LogLevel::kNone:
            return DELL_none;
        case somi::props::Hl7RemoteEntry::LogLevel::kError:
            return DELL_error;
        case somi::props::Hl7RemoteEntry::LogLevel::kWarning:
            return DELL_warning;
        case somi::props::Hl7RemoteEntry::LogLevel::kNotification:
            return DELL_notice;
        case somi::props::Hl7RemoteEntry::LogLevel::kInformational:
            return DELL_informational;
        case somi::props::Hl7RemoteEntry::LogLevel::kDebug:
            return DELL_debug;
    }
    return DELL_default;
}

std::string SomiHL7RemoteManager::entryName(const index_type& index, const entry_type& entry)
{
    return std::string("[") + entry.address.toString() + "]." + std::to_string(index);
}

DcmTLSSecurityProfile SomiHL7RemoteManager::tlsProfile(somi::props::Hl7RemoteEntry::SecureTransportConnectionProfile value)
{
    switch (value)
    {
        case somi::props::Hl7RemoteEntry::SecureTransportConnectionProfile::kNONE:
            return TSP_Profile_None;
        case somi::props::Hl7RemoteEntry::SecureTransportConnectionProfile::kBASIC:
            return TSP_Profile_Basic;
        case somi::props::Hl7RemoteEntry::SecureTransportConnectionProfile::kAES:
            return TSP_Profile_AES;
        case somi::props::Hl7RemoteEntry::SecureTransportConnectionProfile::kBCP_195_EXT:
            return TSP_Profile_BCP195_Extended;
        case somi::props::Hl7RemoteEntry::SecureTransportConnectionProfile::kBCP_195_ND:
            return TSP_Profile_BCP195_ND;
        case somi::props::Hl7RemoteEntry::SecureTransportConnectionProfile::kBCP_195_RFC_8996_MOD:
            return TSP_Profile_BCP_195_RFC_8996_Modified;
        case somi::props::Hl7RemoteEntry::SecureTransportConnectionProfile::kBCP_195_RFC_8996:
            return TSP_Profile_BCP_195_RFC_8996;
        case somi::props::Hl7RemoteEntry::SecureTransportConnectionProfile::kBCP_195:
            return TSP_Profile_BCP195;
    }
    return TSP_Profile_BCP195;
}

DcmCertificateVerification SomiHL7RemoteManager::certVerification(somi::props::Hl7RemoteEntry::CertVerification value)
{
    switch (value)
    {
        case somi::props::Hl7RemoteEntry::CertVerification::kIgnoreCertificate:
            return DCV_ignoreCertificate;
        case somi::props::Hl7RemoteEntry::CertVerification::kCheckCertificate:
            return DCV_checkCertificate;
        case somi::props::Hl7RemoteEntry::CertVerification::kRequireCertificate:
            return DCV_requireCertificate;
    }
    return DCV_requireCertificate;
}
