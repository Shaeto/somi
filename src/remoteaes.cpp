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

#include <somi/remoteaes.h>
#include <somi/globals.h>
#include <somi/classes.h>
#include <somi/scripting/library.h>
#include <somi/automan.h>
#include <somi/stats.h>
#include <somi/logaccess.h>
#include <somi/dicom/scudcm.h>
#include <dcmtk/dcmtls/tlsciphr.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/dicom/scu.h>
#include <somi/global_logfactory.h>
#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/properties.h>
#include <somi/properties/aeremoteentry.h>
#include <somi/properties/aeremotetable.h>
#include <somi/properties/index.h>
#include <somi/scripting/factory.h>
#include <ctime>
#include <algorithm>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct T_ASC_Association;

// deAeRemoteManager
SomiAeRemoteManager::SomiAeRemoteManager(somi::props::AeRemoteTable& table)
: TableManager<somi::props::AeRemoteTable>(table)
, SomiLogger(getLogStorageFactory(), SOMI_REMOTEAE_LOG)
{
}

SomiAeRemoteManager::~SomiAeRemoteManager(void)
{
}

bool SomiAeRemoteManager::open(void)
{
    return true;
}

bool SomiAeRemoteManager::getEntryByUID(
    const std::string& uid, std::function<void(const index_type& index, const entry_type& entry)> reader) const
{
    bool found_entry = false;

    m_table.getEach(
        [&reader, &uid, &found_entry](const auto& idx, const auto& entry) -> bool
        {
            if (entry.uid == uid)
            {
                found_entry = true;
                if (reader)
                    reader(idx, entry);
                return false;
            }
            return true;
        });

    return found_entry;
}

bool SomiAeRemoteManager::findEntry(MatchType match_type,
    const somi::net::Address& address,
    std::function<void(const index_type& index, const entry_type& entry)> reader) const
{
    if (address.scheme().typeof() == somi::net::Scheme::Type::config)
    {
        // we wait for config:///aeRemoteTable/[index]

        if (address.path().components().size() != 2 || address.path().components()[0] != "aeRemoteTable")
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

    bool found_entry = false;

    // ищем на полное совпадение по адресу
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

    // если параметр match_type позволяет - ищем по упрощённым условиям
    if (!found_entry && match_type != kFull)
    {
        m_table.getEach(
            [&reader, &address, &found_entry, match_type](const auto& idx, const auto& e) -> bool
            {
                auto schema = e.address.scheme().typeof();

                switch (match_type)
                {
                    case kAnySchemaSameAE:
                        if ((schema == somi::net::Scheme::Type::dicom || schema == somi::net::Scheme::Type::dicoms
                                || schema == somi::net::Scheme::Type::dicomweb || schema == somi::net::Scheme::Type::dicomwebs)
                            && e.address.path().matches(address.path()))
                        {
                            if (reader)
                                reader(idx, e);
                            found_entry = true;
                            return false;
                        }
                        break;
                    case kAnySchemaSameAE_HostOrPort:
                        if ((schema == somi::net::Scheme::Type::dicom || schema == somi::net::Scheme::Type::dicoms
                                || schema == somi::net::Scheme::Type::dicomweb || schema == somi::net::Scheme::Type::dicomwebs)
                            && e.address.path().matches(address.path())
                            && (e.address.host().matches(address.host()) || e.address.port().matches(address.port())))
                        {
                            if (reader)
                                reader(idx, e);
                            found_entry = true;
                            return false;
                        }
                        break;
                    case kFull:
                        // cppcheck
                        break;
                }
                return true;
            });
    }

    return found_entry;
}

bool SomiAeRemoteManager::entryExists(const somi::net::Address& address) const
{
    return findEntry(kFull, address, [](const index_type&, const entry_type&) {});
}

size_t SomiAeRemoteManager::monitoringList(std::map<index_type, unsigned int>& list) const
{
    return m_table.getEach(
        [&list](const auto& idx, const auto& e) -> bool
        {
            if (e.checkConnection > 0)
            {
                list[idx] = e.checkConnection;
            }
            return true;
        });
}

OFCondition SomiAeRemoteManager::set_aeRemoteLastCheckConnectionStatus(
    index_type index, somi::props::AeRemoteEntry::LastCheckConnectionStatus status)
{
    return m_table.set(index,
        [&status]([[maybe_unused]] const auto& idx, auto& e, [[maybe_unused]] const auto& u) -> OFCondition
        {
            e.lastCheckConnectionStatus = status;
            return EC_Normal;
        });
}

OFCondition SomiAeRemoteManager::report_aeRemoteLastCheckConnectionStatus(
    index_type index, somi::props::AeRemoteEntry::LastCheckConnectionStatus status)
{
    return m_table.set(index,
        [&status]([[maybe_unused]] const auto& idx, auto& e, [[maybe_unused]] const auto& u) -> OFCondition
        {
            e.lastCheckConnectionStatus = status;
            e.lastCheckConnectionDate = time(nullptr);
            e.checkConnectionNumTries++;
            if (status == somi::props::AeRemoteEntry::LastCheckConnectionStatus::kDccDied)
                e.checkConnectionNumFailed++;
            return EC_Normal;
        });
}

OFCondition SomiAeRemoteManager::openSCU(MatchType match_type,
    [[maybe_unused]] somi::net::Address callingAddress,
    somi::net::Address calledAddress,
    std::unique_ptr<somi::dicom::scu>& scu,
    [[maybe_unused]] unsigned int timeout) const
{
    somi::props::AeRemoteEntry entry;

    scu.reset();

    findEntry(match_type, calledAddress, [](const auto&, const auto&) {});

    return EC_IllegalParameter;
}

OFCondition SomiAeRemoteManager::openSCU([[maybe_unused]] somi::net::Address callingAddress,
    [[maybe_unused]] index_type calledIndex,
    std::unique_ptr<somi::dicom::scu>& scu,
    [[maybe_unused]] unsigned int timeout) const
{
    scu.reset();

    return EC_IllegalParameter;
}

OFCondition SomiAeRemoteManager::openSCU(T_ASC_Association* assoc, bool acceptor, std::unique_ptr<somi::dicom::scu>& scu) const
{
    auto scu_ = std::make_unique<somi::dicom::scudcm>(*this,
        somi::dicom::scu_context(getWorkPath(),
            getSOPClassManager(),
            getAutomationManager(),
            getStatKeyManager(),
            getAccessLogger(),
            somi::lua::getFactory()));
    if (scu_ == nullptr)
        return EC_MemoryExhausted;

    OFCondition cond = scu_->open(assoc, acceptor);
    if (cond.bad())
        return cond;

    scu = std::move(scu_);
    return EC_Normal;
}

somi::net::Addresses SomiAeRemoteManager::resolve(const somi::net::Address& address) const
{
    somi::net::Addresses ra;

    if (address.scheme().typeof() == somi::net::Scheme::Type::config)
    {
        // we wait for config:///aeRemoteTable/[index] or config://aeRemoteTable/#tag

        if (address.path().components().size() != 2 || address.path().components()[0] != "aeRemoteTable")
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

bool SomiAeRemoteManager::updateEntry(const somi::net::Address& address,
    std::function<bool(const index_type& index, entry_type& entry, typename entry_type::ChangeMask& change_mask)> updater)
{
    index_type update_index;

    if (!updater)
        return false;

    if (findEntry(kFull,
            address,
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

void SomiAeRemoteManager::updateDICOMSent(const index_type& index, unsigned long studies, unsigned long images)
{
    if (studies || images)
        m_table.update(index,
            [studies, images]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
            {
                using EntryType = std::remove_cvref_t<decltype(entry)>;
                entry.imagesSent += images;
                change_mask.set(EntryType::FieldIndex::ImagesSent);
                entry.studiesSent += static_cast<unsigned int>(studies);
                change_mask.set(EntryType::FieldIndex::StudiesSent);
                return true;
            });
}

void SomiAeRemoteManager::updateDICOMReceived(const index_type& index, unsigned long studies, unsigned long images)
{
    if (studies || images)
        m_table.update(index,
            [studies, images]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
            {
                using EntryType = std::remove_cvref_t<decltype(entry)>;
                entry.imagesReceived += images;
                change_mask.set(EntryType::FieldIndex::ImagesReceived);
                entry.studiesReceived += static_cast<unsigned int>(studies);
                change_mask.set(EntryType::FieldIndex::StudiesReceived);
                return true;
            });
}

void SomiAeRemoteManager::updateTableNetworkStatistic(
    unsigned long index, uint64_t received, uint64_t receive_time, uint64_t sent, uint64_t sent_orig, uint64_t transmit_time)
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
            entry.bytesOriginated += sent_orig;
            change_mask.set(EntryType::FieldIndex::BytesOriginated);
            return true;
        });
}

DcmTLSSecurityProfile SomiAeRemoteManager::tlsProfile(somi::props::AeRemoteEntry::SecureTransportConnectionProfile value)
{
    switch (value)
    {
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kNONE:
            return TSP_Profile_None;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBASIC:
            return TSP_Profile_Basic;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kAES:
            return TSP_Profile_AES;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBCP_195_EXT:
            return TSP_Profile_BCP195_Extended;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBCP_195_ND:
            return TSP_Profile_BCP195_ND;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBCP_195_RFC_8996_MOD:
            return TSP_Profile_BCP_195_RFC_8996_Modified;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBCP_195_RFC_8996:
            return TSP_Profile_BCP_195_RFC_8996;
        case somi::props::AeRemoteEntry::SecureTransportConnectionProfile::kBCP_195:
            return TSP_Profile_BCP195;
    }
    return TSP_Profile_BCP195;
}

DcmCertificateVerification SomiAeRemoteManager::certVerification(somi::props::AeRemoteEntry::CertVerification value)
{
    switch (value)
    {
        case somi::props::AeRemoteEntry::CertVerification::kIgnoreCertificate:
            return DCV_ignoreCertificate;
        case somi::props::AeRemoteEntry::CertVerification::kCheckCertificate:
            return DCV_checkCertificate;
        case somi::props::AeRemoteEntry::CertVerification::kRequireCertificate:
            return DCV_requireCertificate;
    }
    return DCV_requireCertificate;
}

enum_somiLogLevel SomiAeRemoteManager::logLevel(somi::props::AeRemoteEntry::LogLevel value)
{
    switch (value)
    {
        case somi::props::AeRemoteEntry::LogLevel::kDefault:
            return DELL_default;
        case somi::props::AeRemoteEntry::LogLevel::kNone:
            return DELL_none;
        case somi::props::AeRemoteEntry::LogLevel::kError:
            return DELL_error;
        case somi::props::AeRemoteEntry::LogLevel::kWarning:
            return DELL_warning;
        case somi::props::AeRemoteEntry::LogLevel::kNotification:
            return DELL_notice;
        case somi::props::AeRemoteEntry::LogLevel::kInformational:
            return DELL_informational;
        case somi::props::AeRemoteEntry::LogLevel::kDebug:
            return DELL_debug;
    }
    return DELL_default;
}

std::string SomiAeRemoteManager::entryName(const index_type& index, const entry_type& entry)
{
    return std::string("[") + entry.address.toString() + "]." + std::to_string(index);
}
