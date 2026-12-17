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

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <somi/qrcbs.h>
#include <somi/qrcbf.h>
#include <somi/qrcbm.h>
#include <somi/qrcbw.h>
#include <somi/qrcbg.h>
#include <somi/qrcbu.h>
#include <somi/globals.h>
#include <somi/error.h>
#include <somi/logaccess.h>
#include <somi/logger/utils.h>
#include <somi/net/utils.h>
#include <somi/handler.h>
#include <somi/localaes.h>
#include <somi/remoteaes.h>
#include <somi/storages.h>
#include <somi/acl.h>
#include <somi/aes.h>
#include <somi/utils/list.h>
#include <somi/utils/utils.h>
#include <somi/utils/strutil.h>
#include <somi/dataobj.h>
#include <somi/classes.h>
#include <somi/process.h>
#include <somi/commitq.h>
#include <somi/data/keyvalues.h>
#include <somi/proxies.h>
#include <somi/proxyman.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dcmetinf.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dcsequen.h>
#include <dcmtk/dcmdata/dcstack.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dcompat.h>
#include <dcmtk/dcmnet/dicom.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/dul.h>
#include <dcmtk/dcmnet/diutil.h>
#include <dcmtk/ofstd/ofstd.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <somi/dcmqrdba.h>
#include <somi/global_logfactory.h>
#include <somi/incoming.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/properties/aeaclentry.h>
#include <somi/properties/aelocalentry.h>
#include <somi/properties/aelocaltable.h>
#include <somi/properties/aeremoteentry.h>
#include <somi/properties/aeremotetable.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/incomingcallentry.h>
#include <somi/properties/index.h>
#include <somi/net/statistic.h>
#include <somi/storagebase.h>
#include <somi/worker.h>
#include <algorithm>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

BEGIN_EXTERN_C
END_EXTERN_C

#ifdef _MSC_VER
#include <ws2tcpip.h>
#endif

using namespace std::literals::string_view_literals;

namespace somi
{

namespace dicom
{

// request handler class

RequestHandlerWorker::RequestHandlerWorker(uint64_t worker_id)
: somi::parallel::worker(worker_id)
, SomiLogger(getLogStorageFactory(), SOMI_DICOMCOMMANDHANDLER_LOG)
, m_aeicProgressStatus(getIncomingCallManager()->makeEntry())
{
    m_net = nullptr;
    m_assoc = nullptr;
    m_refuseAssociation = false;
    m_rejectWithoutImplementationUID = false;

    m_nGoodCEchoRequests = 0;
    m_nBadCEchoRequests = 0;
    m_nGoodCStoreRequests = 0;
    m_nBadCStoreRequests = 0;
    m_nGoodCFindRequests = 0;
    m_nBadCFindRequests = 0;
    m_nGoodCMoveRequests = 0;
    m_nBadCMoveRequests = 0;

    m_nImagesReceived = 0;
    m_nImagesDuplicatesReceived = 0;
    m_nStudiesReceived = 0;

    m_timeout = 60;

    /// default calling device settings (copy from AeRemoteEntry)
    m_aeRemoteEnabled = false;
    m_aeRemoteAcceptUnknownSOPClasses = false;
    m_aeRemoteLogLevel = DELL_default;
    m_aeRemoteTimeout = 0;
    m_aeRemoteIgnoreCStoreData = false;

    /// default called device settings (copy from AeLocalEntry)
    m_aeLocalEnabled = false;
    m_aeLocalAcceptUnknownSOPClasses = false;
    m_aeLocalCompleteStudyMode = -1;
    m_aeLocalLogLevel = DELL_default;
    m_aeLocalRegisterUnknownModalities = somi::props::AeLocalEntry::RegisterUnknownModalities::kRumDisabled;
    m_aeLocalStorageCommitMode = somi::props::AeLocalEntry::StorageCommitMode::kSync;
    m_aeLocalTimeout = 0;

    /// acl settings
    m_aeclAccessMode = somi::props::AeACLEntry::AccessMode::kNoAccess;
}

RequestHandlerWorker::~RequestHandlerWorker(void)
{
    closeNetwork();
}

void RequestHandlerWorker::closeNetwork(void)
{
    if (m_assoc)
    {
        ASC_dropSCPAssociation(m_assoc);
        ASC_destroyAssociation(&m_assoc);
    }
    if (m_net)
    {
        ASC_dropNetwork(&m_net);
    }
}

void RequestHandlerWorker::capture_aeRemoteFields(unsigned long index, const somi::props::AeRemoteEntry& entry)
{
    m_aeRemoteIndex = index;

    m_aeRemoteEnabled = entry.enabled;
    m_aeRemoteAcceptUnknownSOPClasses = entry.acceptUnknownSopclasses;
    m_aeRemoteAddress = entry.address;
    m_aeRemoteLogLevel = SomiAeRemoteManager::logLevel(entry.logLevel);
    m_aeRemoteSupportedCharacterSet = entry.supportedCharacterSet;
    m_aeRemoteTimeout = entry.timeout;
    m_aeRemoteIgnoreCStoreData = entry.ignoreCstoreData;
}

void RequestHandlerWorker::capture_aeLocalFields(unsigned long index, const somi::props::AeLocalEntry& entry)
{
    m_aeLocalIndex = index;

    m_aeLocalEnabled = entry.enabled;
    m_aeLocalAcceptUnknownSOPClasses = entry.acceptUnknownSopclasses;
    m_aeLocalAddress = entry.address;
    m_aeLocalCompleteStudyMode = entry.completeStudyMode;
    m_aeLocalLogLevel = SomiAeLocalManager::logLevel(entry.logLevel);
    m_aeLocalRegisterUnknownModalities = entry.registerUnknownModalities;
    m_aeLocalStorageCommitMode = entry.storageCommitMode;
    m_aeLocalStorageName = entry.storageName;
    m_aeLocalSupportedCharacterSet = entry.supportedCharacterSet;
    m_aeLocalWorklistScheduledStationAETitle = entry.worklistScheduledStationAetitle;
    m_aeLocalTimeout = entry.timeout;
}


void RequestHandlerWorker::capture_aeACLFields(unsigned long index, const somi::props::AeACLEntry& entry)
{
    m_aeclIndex = index;

    m_aeclAccessMode = entry.accessMode;
}

void RequestHandlerWorker::run()
{
    std::unique_ptr<DcmQueryRetrieveDatabaseHandle> dbHandle;
    bool requestProcessed = false;
    std::string temp_str;

    // таймер начала/конца процесса обработки
    SomiStartStopWatch(DELL_debug,
        somi::strutil::format(temp_str,
            256,
            "DICOM request handler %s -> %s",
            m_session.callingAddress().toString().c_str(),
            m_session.calledAddress().toString().c_str()));

    uint64_t bytesReceived = 0, bytesSent = 0;

    // запрашиваем стартовый минимум конфигурации DICOM Net
    unsigned int maxReceivePDULength = ASC_MAXIMUMPDUSIZE;
    getAES()->getLocalAEManager()->getServiceConfiguration(m_session.calledAddress(), maxReceivePDULength);

    // okay, NOW we can try to receive association
    OFCondition cond = ASC_receiveAssociation(m_net, &m_assoc, maxReceivePDULength);
    if (cond.bad())
    {
        getAccessLogger()->OnDicomInStart(m_session);
        _somiVLOG_WARN("Unable to accept association request: %s", cond.text());

        cond = ASC_dropAssociation(m_assoc);
        if (cond.bad())
        {
            _somiVLOG_WARN("Failed to drop association: %s", DimseCondition::dump(temp_str, cond).c_str());
        }
        cond = ASC_destroyAssociation(&m_assoc);
        if (cond.bad())
        {
            _somiVLOG_WARN("Failed to destroy association: %s", DimseCondition::dump(temp_str, cond).c_str());
        }
        getAccessLogger()->OnDicomInEnd(m_session);
        return;
    }

    // дополняем адреса участников сессии
    {
        DIC_AE callingTitle, calledTitle;
        ASC_getAPTitles(m_assoc->params, callingTitle, sizeof(callingTitle), calledTitle, sizeof(calledTitle), NULL, 0);
        m_session.callingAE(callingTitle);
        m_session.calledAE(calledTitle);
    }

    {
        // уточняем префикс логов с учётом нового знания о AE Titles
        std::string log_prefix;
        log_prefix = std::string("{") + m_session.callingAE() + ":" + m_session.callingHost() + ":"
            + std::to_string(m_session.callingPort()) + "}->" + "{" + m_session.calledAE() + ":"
            + i2ostr(m_session.calledPort());
        if (m_session.calledHost().length())
            log_prefix += std::string(":") + m_session.calledHost();

        log_prefix += "}";

        setLogPrefix(log_prefix);
    }

    getAccessLogger()->OnDicomInStart(m_session);

    somi::net::StatisticStopWatch localStatUpdater, remoteStatUpdater, globalStatUpdater;
    char buf[BUFSIZ];

    // first, check if remote destination is known device

    globalStatUpdater.start(getAES());

    getIncomingCallManager()->updateEntry(m_aeicProgressStatus.index(),
        [this]([[maybe_unused]] const auto& index, auto& entry, auto& change_mask) -> bool
        {
            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.template set_and_track<EntryType::FieldIndex::Cid>(entry.cid, m_session.cid(), change_mask);
            entry.template set_and_track<EntryType::FieldIndex::Caller>(entry.caller, m_session.callingAddress(), change_mask);
            entry.template set_and_track<EntryType::FieldIndex::Callee>(entry.callee, m_session.calledAddress(), change_mask);
            entry.template set_and_track<EntryType::FieldIndex::Started>(entry.started, time(0), change_mask);
            entry.template set_and_track<EntryType::FieldIndex::Type>(
                entry.type, somi::props::IncomingCallEntry::Type::kUrnSomiDicomNet, change_mask);
            somi::strutil::format(entry.protocol_details,
                512,
                "PDU %u, Caller Class UID: %s, Caller Impl Version: %s",
                static_cast<unsigned int>(
                    std::min(m_assoc->params->ourMaxPDUReceiveSize, m_assoc->params->theirMaxPDUReceiveSize)),
                m_assoc->params->theirImplementationClassUID,
                m_assoc->params->theirImplementationVersionName);
            return true;
        });

    // копируем адрес вызывающего
    somi::net::Address callingAddressAnyPort = m_session.callingAddress();
    // в данном случае нас не интересует его удалённый порт
    callingAddressAnyPort.port(somi::net::Port::Type::any);
    // опциональный адрес на случай разрешения IP в имя хоста
    std::optional<somi::net::Address> callingHostAddrAnyPort;

    if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
            callingAddressAnyPort,
            [this](const auto& index, const auto& entry)
            {
                capture_aeRemoteFields(index, entry);
            }))
    {
        // resolve host name by address and try to find record again
        somi::net::Address callingHostAddr;
        if (somi::net::Utils::resolveIPToHostName(callingAddressAnyPort, callingHostAddr).good())
        {
            callingHostAddrAnyPort = callingHostAddr;

            if (getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
                    callingHostAddr,
                    [this](const auto& index, const auto& entry)
                    {
                        capture_aeRemoteFields(index, entry);
                    }))
            {
                _somiVLOG_DEBUG("got remote device record by host name %s (%s)",
                    callingHostAddr.host().toString().c_str(),
                    m_session.callingHost().c_str());
            }
        }
    }

    if (!m_aeRemoteIndex.has_value())
    {
        _somiVLOG_WARN("Unknown calling AE title '%s' host '%s' -> '%s'",
            m_session.callingAE().c_str(),
            m_session.callingAddress().toString().c_str(),
            m_session.calledAddress().toString().c_str());

        m_aeRemoteAddress = m_session.callingAddress();
        m_aeRemoteEnabled = true;
    }
    else
    {
        _somiVLOG_INFO("The remote device is identified as '%s', '%s'",
            std::to_string(m_aeRemoteIndex.value()).c_str(),
            m_aeRemoteAddress.toString().c_str());

        if (m_aeRemoteIndex.has_value())
            remoteStatUpdater.start(m_aeRemoteIndex.value(), getAES()->getRemoteAEManager());

        m_timeout = getAES()->getTimeout(m_aeRemoteTimeout);
    }

    if (!m_refuseAssociation && !m_aeRemoteEnabled)
    {
        _somiVLOG_WARN("Calling AE title disabled, '%s' host '%s', will refuse AQ",
            m_session.callingAE().c_str(),
            m_session.callingHost().c_str());
        refuseAssociation(&m_assoc, DE_Disabled);
        goto cleanup2;
    }

    if (m_refuseAssociation)
    {
        refuseAssociation(&m_assoc, DE_Forced);
        goto cleanup2;
    }

    /* set our app title */
    ASC_setAPTitles(m_assoc->params, NULL, NULL, m_assoc->params->DULparams.calledAPTitle);

    /* acknowledge or reject this association */
    cond = ASC_getApplicationContextName(m_assoc->params, buf, sizeof(buf));
    if ((cond.bad()) || strcmp(buf, UID_StandardApplicationContext) != 0)
    {
        _somiVLOG_WARN("Association Rejected: bad application context name: %s", buf);
        refuseAssociation(&m_assoc, DE_BadAppContext);
        goto cleanup2;
    }
    else if (m_rejectWithoutImplementationUID && strlen(m_assoc->params->theirImplementationClassUID) == 0)
    {
        refuseAssociation(&m_assoc, DE_NoImplementationClassUid);
        goto cleanup2;
    }

    if (getAES()->getLocalAEManager()->findEntry(m_session.calledAddress(),
            [this](const auto& index, const auto& entry)
            {
                capture_aeLocalFields(index, entry);
            }))
    {
        _somiVLOG_INFO("The local device is identified as '%s', '%s'",
            std::to_string(m_aeLocalIndex.value()).c_str(),
            m_aeLocalAddress.toString().c_str());

        localStatUpdater.start(m_aeLocalIndex.value(), getAES()->getLocalAEManager());

        if (m_aeLocalAddress.path().typeof() == somi::net::Path::Type::any)
        {
            // mutate listening ae title to the requested name (promiscuous mode)

            somi::net::Address localAddress(m_aeLocalAddress.scheme(),
                m_aeLocalAddress.host(),
                m_aeLocalAddress.port(),
                somi::net::Path(m_session.calledAE()));

            m_aeLocalAddress = localAddress;
        }

        unsigned int timeout = getAES()->getTimeout(m_aeLocalTimeout);

        m_timeout = timeout > m_timeout ? timeout : m_timeout;
    }

    _somiVLOG_DEBUG("Set connection timeout to %us", m_timeout);

    if (!getAES()->getACLManager()->findEntry(callingAddressAnyPort,
            m_aeRemoteIndex.has_value(),
            m_session.calledAddress(),
            m_aeLocalIndex.has_value(),
            [this](const auto& index, const auto& entry)
            {
                if (entry.enabled)
                    capture_aeACLFields(index, entry);
            }))
    {
        // resolve host name by address and try to find record again
        if (!callingHostAddrAnyPort.has_value())
        {
            somi::net::Address callingHostAddr;
            if (somi::net::Utils::resolveIPToHostName(callingAddressAnyPort, callingHostAddr).good())
            {
                callingHostAddrAnyPort = callingHostAddr;
            }
        }

        if (callingHostAddrAnyPort.has_value())
        {
            if (getAES()->getACLManager()->findEntry(*callingHostAddrAnyPort,
                    m_aeRemoteIndex.has_value(),
                    m_session.calledAddress(),
                    m_aeLocalIndex.has_value(),
                    [this](const auto& index, const auto& entry)
                    {
                        if (entry.enabled)
                            capture_aeACLFields(index, entry);
                    }))
            {
                _somiVLOG_DEBUG("got acl record by host name %s (%s)",
                    callingHostAddrAnyPort->host().toString().c_str(),
                    m_session.callingHost().c_str());
            }
        }
    }

    if (m_aeRemoteIndex.has_value())
    {
        if (m_aeRemoteLogLevel > getLogFilter())
        {
            setLogFilter(m_aeRemoteLogLevel);
        }
    }

    if (m_aeLocalIndex.has_value())
    {
        if (m_aeLocalLogLevel > getLogFilter())
        {
            setLogFilter(m_aeLocalLogLevel);
        }

        if ((m_aeLocalRegisterUnknownModalities == somi::props::AeLocalEntry::RegisterUnknownModalities::kRumAeOnly
                || m_aeLocalRegisterUnknownModalities == somi::props::AeLocalEntry::RegisterUnknownModalities::kRumAeAndAddr)
            && !m_aeRemoteIndex.has_value() && m_aeLocalEnabled && m_aeclIndex.has_value()
            && m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kNoAccess)
        {
            if (m_aeLocalRegisterUnknownModalities == somi::props::AeLocalEntry::RegisterUnknownModalities::kRumAeAndAddr
                || !getAES()->getRemoteAEManager()->entryExists(m_session.callingAddress()))
            {
                somi::props::AeRemoteTable::entry_type new_entry;

                new_entry.address = somi::net::Address(somi::net::Scheme::Type::dicom,
                    somi::net::Host(m_session.callingHost()),
                    somi::net::Port(static_cast<int>(getAES()->get_aeDefaultRemoteUnknownPort())),
                    somi::net::Path(m_session.callingAE()));
                new_entry.enabled = true;

                // time to insert new record into table of remote devices
                OFCondition add_cond = getPropertiesManager()->persistence().get_aeRemoteTable().add(
                    [&new_entry]([[maybe_unused]] const auto& idx, auto& e, [[maybe_unused]] const auto& u)
                    {
                        e = new_entry;
                        return EC_Normal;
                    });
                if (add_cond.good())
                {
                    _somiVLOG_WARN(
                        "Registered new remote device %s:%s please go to device settings and change default port (%u) and connections preferences",
                        m_session.callingAE().c_str(),
                        m_session.callingHost().c_str(),
                        getAES()->get_aeDefaultRemoteUnknownPort());
                }
                else
                {
                    _somiVLOG_ERR("Failed to register new remote device %s:%s : %s",
                        m_session.callingAE().c_str(),
                        m_session.callingHost().c_str(),
                        add_cond.text());
                }
            }
            else
            {
                // iterate through remote devices may be we have to update host name (pseudo-dynamic registration)
                bool found_entry_for_update = false;
                somi::props::AeRemoteTable::index_type update_index;

                getPropertiesManager()->persistence().get_aeRemoteTable().getEach(
                    [this, &found_entry_for_update]([[maybe_unused]] const auto& idx, const auto& e) -> bool
                    {
                        if (e.allowUpdateHostName && e.address.toString() == m_session.callingAE()
                            && e.address.host().tcp_hostname() != m_session.callingHost())
                        {
                            found_entry_for_update = true;
                            return false;
                        }
                        return true;
                    });

                if (found_entry_for_update)
                {
                    somi::net::Address prev_aeRemoteAddress;
                    OFCondition update_cond = getPropertiesManager()->persistence().get_aeRemoteTable().set(update_index,
                        [this, &prev_aeRemoteAddress](
                            [[maybe_unused]] const auto& idx, auto& e, [[maybe_unused]] const auto& u) -> OFCondition
                        {
                            prev_aeRemoteAddress = e.address;

                            e.address = somi::net::Address(prev_aeRemoteAddress.scheme(),
                                m_session.callingHost(),
                                prev_aeRemoteAddress.port(),
                                prev_aeRemoteAddress.path());
                            return EC_Normal;
                        });
                    if (update_cond.good())
                    {
                        _somiVLOG_WARN("Updated host name of remote device index %s ae %s from '%s' to '%s'",
                            std::string(update_index).c_str(),
                            m_session.callingAE().c_str(),
                            prev_aeRemoteAddress.host().tcp_hostname().c_str(),
                            m_session.callingHost().c_str());
                    }
                    else
                    {
                        _somiVLOG_ERR("Failed to updated host name of remote device index %s ae %s from '%s' to '%s' : %s",
                            std::string(update_index).c_str(),
                            m_session.callingAE().c_str(),
                            prev_aeRemoteAddress.host().tcp_hostname().c_str(),
                            m_session.callingHost().c_str(),
                            update_cond.text());
                    }
                }
            }
        }
    }

    _somiVLOG_INFO("Association Received, called AE: %s, calling AE: %s, calling host: %s (%s)",
        m_session.calledAE().c_str(),
        m_session.callingAE().c_str(),
        m_session.callingHost().c_str(),
        m_session.callingHost().c_str());


    if (!m_aeLocalIndex.has_value() || !m_aeLocalEnabled || !m_aeclIndex.has_value()
        || m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kNoAccess)
    {
        _somiVLOG_WARN("Association Rejected: Unknown/Disabled Local AE Title '%s' or no ACL record for remote device '%s'",
            m_session.calledAE().c_str(),
            m_session.callingAE().c_str());
        refuseAssociation(&m_assoc, DE_CalledAETitleNotRecognized);

        std::string rejMsg;

        if (!m_aeLocalIndex.has_value())
        {
            rejMsg = "Unknown Local AE";
        }
        else if (!m_aeLocalEnabled)
        {
            rejMsg = "Local AE disabled";
        }
        else if (!m_aeclIndex.has_value())
        {
            rejMsg = "no ACL record";
        }
        else if (m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kNoAccess)
        {
            rejMsg = "Access denied";
        }
        else
        {
            rejMsg = "Unknown error";
        }
        getAccessLogger()->OnDicomAccess(m_session, "Association", false, 0, rejMsg.c_str());
        goto cleanup2;
    }
    else
    {
        cond = EC_Normal;

        auto storage = getStorageManager()->getStorageByName(m_aeLocalStorageName);
        if (storage)
        {
            dbHandle = getStorageManager()->createDbHandler(m_aeLocalStorageName, m_session);
            if (dbHandle.get() == nullptr)
            {
                std::string s = "RequestHandlerWorker: Cannot open database, storage: ";
                s += m_aeLocalStorageName;
                cond = makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, s.c_str());
            }
            else
            {
                // check if storage is ready to receive data
                if (!storage->canStore() && hasAnyStorageContexts())
                {
                    std::string s = "Association Rejected: storage " + m_aeLocalStorageName + " is not ready to receive data";
                    cond = makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, s.c_str());
                }
            }
        }
        else
        {
            std::string s = "RequestHandlerWorker: Cannot open storage: ";
            s += m_aeLocalStorageName;
            cond = makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, s.c_str());
        }

        if (cond.bad())
        {
            _somiLOG_ERR(cond.text());
            refuseAssociation(&m_assoc, DE_NoAcceptableContexts);
            getAccessLogger()->OnDicomAccess(m_session, "Association", false, 0, "storage not ready");
            goto cleanup2;
        }

        cond = negotiateAssociation();
        if (cond.bad())
        {
            std::string temp_str1;

            _somiVLOG_WARN("Failed to negotiate association: %s\n%s",
                DimseCondition::dump(temp_str, cond).c_str(),
                ASC_dumpParameters(temp_str1, m_assoc->params, ASC_ASSOC_AC).c_str());
            goto cleanup;
        }

        if (ASC_countAcceptedPresentationContexts(m_assoc->params) == 0)
        {
            _somiLOG_WARN("No Acceptable Presentation Contexts!");

            std::string tempStr;
            ASC_dumpParameters(tempStr, m_assoc->params, ASC_ASSOC_RJ);
            _somiLOG_INFO(ASC_dumpParameters(tempStr, m_assoc->params, ASC_ASSOC_RJ));

            refuseAssociation(&m_assoc, DE_NoAcceptableContexts);
            goto cleanup2;
        }

        cond = ASC_acknowledgeAssociation(m_assoc);
        if (cond.bad())
        {
            _somiVLOG_ERR("Failed to acknowledge association: %s", DimseCondition::dump(temp_str, cond).c_str());

            _somiLOG_WARN(ASC_dumpParameters(temp_str, m_assoc->params, ASC_ASSOC_AC));
            goto cleanup;
        }

        _somiVLOG_INFO("Negotiated:\n%s", ASC_dumpParameters(temp_str, m_assoc->params, ASC_ASSOC_AC).c_str());

        _somiVLOG_INFO("Association Acknowledged (Max Send PDV: %lu)", m_assoc->sendPDVLength);
    }

#ifdef BUGGY_IMPLEMENTATION_CLASS_UID_PREFIX
    /* active the dcmPeerRequiresExactUIDCopy workaround code
     * (see comments in dimse.h) for a implementation class UID
     * prefix known to exhibit the buggy behaviour.
     */
    if (0
        == strncmp(assoc->params->theirImplementationClassUID,
            BUGGY_IMPLEMENTATION_CLASS_UID_PREFIX,
            strlen(BUGGY_IMPLEMENTATION_CLASS_UID_PREFIX)))
    {
        dcmEnableAutomaticInputDataCorrection.set(false);
        dcmPeerRequiresExactUIDCopy.set(true);
    }
#endif

    /* now do the real work, i.e. receive DIMSE commmands over the network connection */
    /* which was established and handle these commands correspondingly. In case of */
    /* storscp only C-ECHO-RQ and C-STORE-RQ commands can be processed. */
    cond = handleAssociation(*dbHandle, getAES()->correctUIDPadding());

    requestProcessed = true;

    if (cond == DUL_PEERREQUESTEDRELEASE)
    {
        _somiLOG_INFO("Association Release");
        cond = ASC_acknowledgeRelease(m_assoc);
    }
    else if (cond == DUL_PEERABORTEDASSOCIATION)
    {
        _somiLOG_INFO("Association Aborted");
    }
    else
    {
        _somiLOG_ERR("DIMSE Failure (aborting association)");
        /* some kind of error so abort the association */
        cond = ASC_abortAssociation(m_assoc);
    }

    if (m_assoc && m_assoc->DULassociation)
    {
        DcmTransportConnection* transport = DUL_getTransportConnection(m_assoc->DULassociation);
        if (transport)
        {
            transport->getPeerStatistics(&bytesReceived, &bytesSent);
            _somiVLOG_DEBUG(
                "Network Statistics - received: %" PRIu64 " bytes, sent: %" PRIu64 " bytes", bytesReceived, bytesSent);
        }
        else
        {
            _somiLOG_WARN("Can't update statistics, transport==NULL");
        }
    }
    else
    {
        _somiLOG_WARN("Can't update statistics, assoc==NULL");
    }
cleanup:
    cond = ASC_dropSCPAssociation(m_assoc, static_cast<int>(m_timeout));
    if (cond.bad())
    {
        _somiVLOG_WARN("Failed to drop association: %s", DimseCondition::dump(temp_str, cond).c_str());
    }
    cond = ASC_destroyAssociation(&m_assoc);
    if (cond.bad())
    {
        _somiVLOG_WARN("Failed to destroy association: %s", DimseCondition::dump(temp_str, cond).c_str());
    }
cleanup2:
    globalStatUpdater.update(bytesReceived, bytesSent, bytesSent);
    globalStatUpdater.stop();

    if (m_aeRemoteIndex.has_value())
        getPropertiesManager()->persistence().get_aeRemoteTable().update(m_aeRemoteIndex.value(),
            [this, requestProcessed]([[maybe_unused]] const auto& index, auto& entry, auto& change_mask) -> bool
            {
                using EntryType = std::remove_cvref_t<decltype(entry)>;
                entry.imagesReceived += m_nImagesReceived;
                change_mask.set(EntryType::FieldIndex::ImagesReceived);
                entry.studiesReceived += m_nStudiesReceived;
                change_mask.set(EntryType::FieldIndex::StudiesReceived);
                entry.inRequests++;
                change_mask.set(EntryType::FieldIndex::InRequests);
                return true;
            });

    remoteStatUpdater.update(bytesReceived, bytesSent, bytesSent);
    remoteStatUpdater.stop();

    if (m_aeLocalIndex.has_value())
        getPropertiesManager()->persistence().get_aeLocalTable().update(m_aeLocalIndex.value(),
            [this, requestProcessed]([[maybe_unused]] const auto& index, auto& entry, auto& change_mask) -> bool
            {
                using EntryType = std::remove_cvref_t<decltype(entry)>;
                entry.inRequests++;
                change_mask.set(EntryType::FieldIndex::InRequests);
                if (requestProcessed)
                {
                    entry.imagesReceived += m_nImagesReceived;
                    entry.studiesReceived += m_nStudiesReceived;
                    change_mask.set(EntryType::FieldIndex::ImagesReceived);
                    change_mask.set(EntryType::FieldIndex::StudiesReceived);
                }
                else
                {
                    entry.inRequestsRejected++;
                    change_mask.set(EntryType::FieldIndex::InRequestsRejected);
                }
                return true;
            });

    getAES()->updateDICOMReceived(m_nImagesReceived, m_nImagesDuplicatesReceived, m_nStudiesReceived);

    localStatUpdater.update(bytesReceived, bytesSent, bytesSent);
    localStatUpdater.stop();

    getAccessLogger()->OnDicomInEnd(m_session);
}

OFCondition RequestHandlerWorker::open(const somi::net::DicomSession& session, std::unique_ptr<somi::net::Connection> con)
{
    if (con.get() == nullptr)
    {
        _somiLOG_ERR("Connection parameter is empty");
        return EC_IllegalParameter;
    }

    m_session = session;

    // устанавливаем префикс логов с точностью как возможно на данный момент
    std::string log_prefix;
    log_prefix = std::string("{") + m_session.callingHost() + ":" + std::to_string(m_session.callingPort()) + "}->" + "{"
        + i2ostr(m_session.calledPort());
    if (m_session.calledHost().length())
        log_prefix += std::string(":") + m_session.calledHost();

    log_prefix += "}";

    setLogPrefix(log_prefix);

    m_timeout = con->getTransferTimeout();
    OFCondition cond = ASC_initializeNetwork(NET_ACCEPTOR, nullptr, 0, con.get(), static_cast<int>(m_timeout), &m_net);
    if (cond.bad())
    {
        _somiVLOG_ERR("Failed to initialize ASC network: %s", cond.text());
        return cond;
    }

    // мы отдали права на владение соединением структуре T_ASC_Network
    (void) con.release();

    return EC_Normal;
}

OFCondition RequestHandlerWorker::echoSCP(
    [[maybe_unused]] const DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_C_EchoRQ* req, T_ASC_PresentationContextID presID)
{
    getIncomingCallManager()->updateDescription(
        m_aeicProgressStatus.index(), std::string("C-ECHO, SOP Class UID: ") + req->AffectedSOPClassUID);

    std::string temp_str;
    _somiLOG_INFO(DIMSE_dumpMessage(temp_str, *req, DIMSE_INCOMING, NULL, presID));
    //        _somiVLOG_INFO("Received Echo SCP RQ: MsgID %d", req->MessageID);
    //        deDIMSE_printCEchoRQ(SomiLoggerLocker(this), *req);

    /* the echo succeeded !! */
    OFCondition cond = DIMSE_sendEchoResponse(m_assoc, presID, req, STATUS_Success, NULL);
    if (cond.bad())
    {
        _somiVLOG_ERR("Echo SCP Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
    }
    else
        _somiLOG_INFO("Echo response sent");
    return cond;
}

static void findCallback(
    /* in */
    void* callbackData,
    bool cancelled,
    T_DIMSE_C_FindRQ* request,
    DcmDataset* requestIdentifiers,
    int responseCount,
    /* out */
    T_DIMSE_C_FindRSP* response,
    DcmDataset** responseIdentifiers,
    DcmDataset** stDetail)
{
    somi::qrcbf::QRList* context = OFstatic_cast(somi::qrcbf::QRList*, callbackData);

    context->callbackHandler(cancelled, request, requestIdentifiers, responseCount, response, responseIdentifiers, stDetail);
}

static void worklistCallback(
    /* in */
    void* callbackData,
    bool cancelled,
    T_DIMSE_C_FindRQ* request,
    DcmDataset* requestIdentifiers,
    int responseCount,
    /* out */
    T_DIMSE_C_FindRSP* response,
    DcmDataset** responseIdentifiers,
    DcmDataset** stDetail)
{
    somi::qrcbw::QRList* context = OFstatic_cast(somi::qrcbw::QRList*, callbackData);

    context->callbackHandler(cancelled, request, requestIdentifiers, responseCount, response, responseIdentifiers, stDetail);
}

static void upsworklistCallback(
    /* in */
    void* callbackData,
    bool cancelled,
    T_DIMSE_C_FindRQ* request,
    DcmDataset* requestIdentifiers,
    int responseCount,
    /* out */
    T_DIMSE_C_FindRSP* response,
    DcmDataset** responseIdentifiers,
    DcmDataset** stDetail)
{
    somi::qrcbu::QRList* context = static_cast<somi::qrcbu::QRList*>(callbackData);

    context->callbackHandler(cancelled, request, requestIdentifiers, responseCount, response, responseIdentifiers, stDetail);
}

OFCondition RequestHandlerWorker::findSCP(
    DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_C_FindRQ* request, T_ASC_PresentationContextID presID)
{
    std::string temp_str;
    OFCondition cond = EC_Normal;

    if (strcmp(request->AffectedSOPClassUID, UID_FINDModalityWorklistInformationModel) == 0
        || strcmp(request->AffectedSOPClassUID, UID_RETIRED_FINDGeneralPurposeWorklistInformationModel) == 0)
    {
        somi::net::DicomSession session(m_session);
        session.msgId(request->MessageID);

        std::string remote_requiredCharset = m_aeRemoteSupportedCharacterSet;
        std::string local_supportedCharset = m_aeLocalSupportedCharacterSet;

        std::string requiredCharset;

        // remote device requirement is more important
        if (remote_requiredCharset.length())
        {
            requiredCharset = remote_requiredCharset;
        }
        else
        {
            requiredCharset = local_supportedCharset;
        }

        somi::qrcbw::QRList context(session,
            m_aeLocalWorklistScheduledStationAETitle,
            requiredCharset,
            db,
            m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kReadOnly
                || m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kReadWrite);

        chainLog(&context);

        getIncomingCallManager()->updateDescription(
            m_aeicProgressStatus.index(), std::string("C-FIND WORKLIST, SOP Class UID: ") + request->AffectedSOPClassUID);

        _somiVLOG_INFO(
            "Received Worklist Request:\n%s", DIMSE_dumpMessage(temp_str, *request, DIMSE_INCOMING, NULL, presID).c_str());

        cond = DIMSE_findProvider(
            m_assoc, presID, request, worklistCallback, &context, DIMSE_NONBLOCKING, static_cast<int>(m_timeout));
    }
    else if (strcmp(request->AffectedSOPClassUID, UID_UnifiedProcedureStepPullSOPClass) == 0
        || strcmp(request->AffectedSOPClassUID, UID_UnifiedProcedureStepWatchSOPClass) == 0)
    {
        somi::net::DicomSession session(m_session);
        session.msgId(request->MessageID);

        std::string remote_requiredCharset = m_aeRemoteSupportedCharacterSet;
        std::string local_supportedCharset = m_aeLocalSupportedCharacterSet;

        std::string requiredCharset;

        // remote device requirement is more important
        if (remote_requiredCharset.length())
        {
            requiredCharset = remote_requiredCharset;
        }
        else
        {
            requiredCharset = local_supportedCharset;
        }

        somi::qrcbu::QRList context(session,
            requiredCharset,
            db,
            m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kReadOnly
                || m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kReadWrite);

        chainLog(&context);

        getIncomingCallManager()->updateDescription(
            m_aeicProgressStatus.index(), std::string("C-FIND UPS, SOP Class UID: ") + request->AffectedSOPClassUID);

        _somiVLOG_INFO(
            "Received UPS Worklist Request:\n%s", DIMSE_dumpMessage(temp_str, *request, DIMSE_INCOMING, NULL, presID).c_str());

        cond = DIMSE_findProvider(
            m_assoc, presID, request, upsworklistCallback, &context, DIMSE_NONBLOCKING, static_cast<int>(m_timeout));
    }
    else
    {
        somi::net::DicomSession session(m_session);
        session.msgId(request->MessageID);

        std::string remote_requiredCharset = m_aeRemoteSupportedCharacterSet;
        std::string local_supportedCharset = m_aeLocalSupportedCharacterSet;

        std::string requiredCharset;

        // remote device requirement is more important
        if (remote_requiredCharset.length())
        {
            requiredCharset = remote_requiredCharset;
        }
        else
        {
            requiredCharset = local_supportedCharset;
        }

        somi::qrcbf::QRList context(session,
            requiredCharset,
            db,
            m_session.calledAE(),
            m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kReadOnly
                || m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kReadWrite);

        chainLog(&context);

        getIncomingCallManager()->updateDescription(
            m_aeicProgressStatus.index(), std::string("C-FIND, SOP Class UID: ") + request->AffectedSOPClassUID);

        _somiVLOG_INFO(
            "Received Find Request:\n%s", DIMSE_dumpMessage(temp_str, *request, DIMSE_INCOMING, NULL, presID).c_str());

        cond = DIMSE_findProvider(
            m_assoc, presID, request, findCallback, &context, DIMSE_NONBLOCKING, static_cast<int>(m_timeout));
    }
    if (cond.bad())
    {
        _somiVLOG_ERR("Find SCP Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
    }
    return cond;
}

static void moveCallback(
    /* in */
    void* callbackData,
    bool cancelled,
    T_DIMSE_C_MoveRQ* request,
    DcmDataset* requestIdentifiers,
    int responseCount,
    /* out */
    T_DIMSE_C_MoveRSP* response,
    DcmDataset** stDetail,
    DcmDataset** responseIdentifiers)
{
    somi::qrcbm::QRData* context = static_cast<somi::qrcbm::QRData*>(callbackData);
    context->callbackHandler(cancelled, request, requestIdentifiers, responseCount, response, stDetail, responseIdentifiers);
}

OFCondition RequestHandlerWorker::moveSCP(
    DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_C_MoveRQ* request, T_ASC_PresentationContextID presID)
{
    std::string temp_str;
    OFCondition cond = EC_Normal;

    getIncomingCallManager()->updateDescription(
        m_aeicProgressStatus.index(), std::string("C-MOVE, SOP Class UID: ") + request->AffectedSOPClassUID);

    somi::net::DicomSession session(m_session);
    session.msgId(request->MessageID);

    somi::qrcbm::QRData context(session,
        db,
        false,
        false,
        false,
        request->Priority,
        m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kReadWrite,
        m_aeicProgressStatus.index());

    if (m_aeLocalIndex.has_value() && m_aeLocalAddress.host().defined())
    {
        context.setOurInterface(m_aeLocalAddress.host().tcp_hostname());
    }

    chainLog(&context);

    _somiVLOG_INFO("Received C-Move Request:\n%s", DIMSE_dumpMessage(temp_str, *request, DIMSE_INCOMING, NULL, presID).c_str());

    cond = DIMSE_moveProvider(m_assoc, presID, request, moveCallback, &context, DIMSE_NONBLOCKING, static_cast<int>(m_timeout));
    if (cond.bad())
    {
        _somiVLOG_ERR("Move SCP Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
    }
    return cond;
}

static void storeCallback(void* callbackData,
    T_DIMSE_StoreProgress* progress,
    T_DIMSE_C_StoreRQ* req,
    char* imageFileName,  // cppcheck-suppress constParameterCallback
    DcmDataset** imageDataSet,
    T_DIMSE_C_StoreRSP* rsp,
    DcmDataset** statusDetail)
{
    SomiQueryRetrieveStoreContext* context = OFstatic_cast(SomiQueryRetrieveStoreContext*, callbackData);
    context->callbackHandler(progress, req, imageFileName, imageDataSet, rsp, statusDetail);
}

OFCondition RequestHandlerWorker::storeSCP(DcmQueryRetrieveDatabaseHandle& db,
    T_DIMSE_C_StoreRQ* req,
    T_ASC_PresentationContextID presID,
    bool correctUIDPadding,
    std::set<std::string>* studiesUIDs)
/*
 * This function processes a DIMSE C-STORE-RQ commmand that was
 * received over the network connection.
 *
 * Parameters:
 *   msg    - [in] The DIMSE C-STORE-RQ message that was received.
 *   presID - [in] The ID of the presentation context which was specified in the PDV which contained
 *                 the DIMSE command.
 */
{
    somi::list params;
    // заготовка для сохранения принятого объекта
    std::unique_ptr<DcmFileFormat> dcmff = std::make_unique<DcmFileFormat>();

    getIncomingCallManager()->updateDescription(
        m_aeicProgressStatus.index(), std::string("C-STORE, SOP Class UID: ") + req->AffectedSOPClassUID);

    // сохраняем данные о сетевых агентах учавствующих в передаче информации
    dcmff->getMetaInfo()->putAndInsertOFStringArray(DCM_SourceApplicationEntityTitle, m_session.callingAE());
    dcmff->getMetaInfo()->putAndInsertOFStringArray(DCM_SendingApplicationEntityTitle, m_session.callingAE());
    if (m_aeRemoteIndex.has_value())
    {
        dcmff->getMetaInfo()->putAndInsertOFStringArray(DCM_SourcePresentationAddress, m_aeRemoteAddress.toString());
        dcmff->getMetaInfo()->putAndInsertOFStringArray(DCM_SendingPresentationAddress, m_aeRemoteAddress.toString());
    }
    if (m_aeLocalIndex.has_value())
    {
        dcmff->getMetaInfo()->putAndInsertOFStringArray(DCM_ReceivingApplicationEntityTitle, m_session.calledAE());
        dcmff->getMetaInfo()->putAndInsertOFStringArray(DCM_ReceivingPresentationAddress, m_aeLocalAddress.toString());
    }

    bool isNewImage = false, isNewStudy = false;
    std::string objDescription, studyUID;

    // заказываем приём данных в уже подготовленный для этого контейнер!
    DcmDataset* dataSet = dcmff->getDataset();

    // лямбда сохранения полученных данных
    SomiQueryRetrieveStoreContext::DataHandler saver
        = [this, req, &db, &dcmff, &params, &isNewImage, &isNewStudy, &objDescription, &studyUID](uint64_t transferBeginTime,
              uint64_t transferEndTime,
              uint64_t dataSize,
              DcmDataset** dataSet_,
              DcmQueryRetrieveDatabaseStatus& dbStatus) -> OFCondition
    {
        if (!dataSet_ || !*dataSet_)
            return EC_IllegalParameter;

        params.Add64("t1", transferBeginTime);
        params.Add64("t2", transferEndTime);
        params.Add64("s1", dataSize);

        OFCondition cond = db.storeRequest(req->AffectedSOPClassUID,
            req->AffectedSOPInstanceUID,
            std::move(dcmff),
            dataSize,
            params,
            isNewImage,
            isNewStudy,
            studyUID,
            objDescription);

        if (cond.bad())
        {
            std::string temp_str;
            _somiVLOG_ERR("storeSCP: Database: storeRequest Failed (%s): %s",
                DU_cstoreStatusString(dbStatus.status()),
                DimseCondition::dump(temp_str, cond).c_str());
            dbStatus.putErrorComments(cond.text());
            dbStatus.setStatus(STATUS_STORE_Error_CannotUnderstand);
            return cond;
        }

        return cond;
    };

    SomiQueryRetrieveStoreContext context(std::move(saver),
        m_aeRemoteIgnoreCStoreData,
        correctUIDPadding,
        m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kWriteOnly
            || m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kReadWrite,
        m_aeicProgressStatus.index());

    chainLog(&context);

    std::string temp_str;
    _somiVLOG_INFO("Received C-Store Request:\n%s", DIMSE_dumpMessage(temp_str, *req, DIMSE_INCOMING, NULL, presID).c_str());

    std::string def_charset = m_aeRemoteSupportedCharacterSet;
    if (!def_charset.empty())
        params.Add("def_charset"sv, def_charset, true);

    if (req->opts & O_STORE_MOVEORIGINATORAETITLE)
    {
        params.Add("mo_ae"sv, std::string_view{ req->MoveOriginatorApplicationEntityTitle }, true);
    }

    if (req->opts & O_STORE_MOVEORIGINATORID)
    {
        params.Add("mo_id"sv, static_cast<int>(req->MoveOriginatorID), true);
    }

    if (m_aeLocalCompleteStudyMode != -1)
        params.Add("complete_mode"sv, m_aeLocalCompleteStudyMode, true);

    std::string imageFileName;
    if (!acceptUnknownSOPClasses() && !dcmIsaStorageSOPClassUID(req->AffectedSOPClassUID))
    {
        /* callback will send back sop class not supported status */
        context.setStatus(STATUS_STORE_Refused_SOPClassNotSupported);
        /* must still receive data */
        imageFileName = NULL_DEVICE_NAME;
    }
    else if (m_aeRemoteIgnoreCStoreData)
    {
        imageFileName = NULL_DEVICE_NAME;
    }

    OFCondition cond = DIMSE_storeProvider(m_assoc,
        presID,
        req,
        imageFileName.empty() ? nullptr : imageFileName.c_str(),
        OFTrue,
        imageFileName.empty() ? &dataSet : nullptr,
        storeCallback,
        reinterpret_cast<void*>(&context),
        DIMSE_NONBLOCKING,
        static_cast<int>(m_timeout));

    if (cond.good())
    {
        if (isNewImage)
            ++m_nImagesReceived;
        else
            ++m_nImagesDuplicatesReceived;

        if (isNewStudy)
            ++m_nStudiesReceived;

        if (studiesUIDs && !studyUID.empty())
            studiesUIDs->insert(studyUID);

        getIncomingCallManager()->updateDescription(m_aeicProgressStatus.index(), objDescription);

        if (m_aeLocalCompleteStudyMode > 0 && !studyUID.empty())
        {
            // use 1 hour interval as protection against accidental triggering
            // association handler will set real time period at end of the session
            getDataProcessor()->taskCompleteStudy(m_aeLocalStorageName, studyUID, "", 60 * 60);
        }

        getIncomingCallManager()->updateProcessedObjects(m_aeicProgressStatus.index(), 1, false);
    }
    else
    {
        _somiVLOG_ERR("Store SCP Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
        if (dcmff && dcmff->getDataset() && dcmff->getDataset()->card())
        {
            db.logCorruptedData(NULL, dcmff->getDataset());
        }
    }

    return cond;
}

bool RequestHandlerWorker::acceptUnknownSOPClasses() const
{
    return getAES()->get_aeDefaultAcceptUnknownSOPClasses() || m_aeRemoteAcceptUnknownSOPClasses
        || m_aeLocalAcceptUnknownSOPClasses;
}

void RequestHandlerWorker::dumpNMessage(T_DIMSE_Message& msg, DcmItem* dataset, bool outgoing)
{
    if (!infoLevelVerbosity() && !debugLevelVerbosity())
        return;

    std::string str;

    DIMSE_dumpMessage(str, msg, outgoing ? DIMSE_OUTGOING : DIMSE_INCOMING, dataset);

    _somiLOG_INFO(str);

    return;
}

static void getCallback(
    /* in */
    void* callbackData,
    bool cancelled,
    T_DIMSE_C_GetRQ* request,
    DcmDataset* requestIdentifiers,
    int responseCount,
    /* out */
    T_DIMSE_C_GetRSP* response,
    DcmDataset** stDetail,
    DcmDataset** responseIdentifiers)
{
    somi::qrcbg::QRData* context = static_cast<somi::qrcbg::QRData*>(callbackData);
    context->callbackHandler(cancelled, request, requestIdentifiers, responseCount, response, stDetail, responseIdentifiers);
}

OFCondition RequestHandlerWorker::getSCP(
    DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_C_GetRQ* request, T_ASC_PresentationContextID presID)
{
    std::string temp_str;
    OFCondition cond = EC_Normal;

    somi::net::DicomSession session(m_session);
    session.msgId(request->MessageID);

    somi::qrcbg::QRData context(session,
        db,
        m_assoc,
        request->MessageID,
        presID,
        request->Priority,
        m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kReadOnly
            || m_aeclAccessMode == somi::props::AeACLEntry::AccessMode::kReadWrite,
        m_aeicProgressStatus.index());

    chainLog(&context);

    getIncomingCallManager()->updateDescription(
        m_aeicProgressStatus.index(), std::string("C-GET, SOP Class UID: ") + request->AffectedSOPClassUID);

    _somiVLOG_INFO("Received C-GET Request:\n%s", DIMSE_dumpMessage(temp_str, *request, DIMSE_INCOMING, NULL, presID).c_str());

    cond = DIMSE_getProvider(m_assoc, presID, request, getCallback, &context, DIMSE_NONBLOCKING, static_cast<int>(m_timeout));
    if (cond.bad())
    {
        _somiVLOG_ERR("Get SCP Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
    }
    return cond;
}

OFCondition RequestHandlerWorker::ngetSCP(
    DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID)
{
    // initialize response message
    std::string temp_str;
    T_DIMSE_Message rsp;

    rsp.CommandField = DIMSE_N_GET_RSP;
    rsp.msg.NGetRSP.MessageIDBeingRespondedTo = rq.msg.NGetRQ.MessageID;
    rsp.msg.NGetRSP.AffectedSOPClassUID[0] = 0;
    rsp.msg.NGetRSP.DimseStatus = STATUS_Success;
    rsp.msg.NGetRSP.AffectedSOPInstanceUID[0] = 0;
    rsp.msg.NGetRSP.DataSetType = DIMSE_DATASET_NULL;
    rsp.msg.NGetRSP.opts = 0;

    OFCondition cond = EC_Normal;
    DcmDataset* rspDataset = NULL;

    getIncomingCallManager()->updateDescription(
        m_aeicProgressStatus.index(), std::string("N-GET, SOP Class UID: ") + rq.msg.NGetRQ.RequestedSOPClassUID);

    if (rq.msg.NGetRQ.DataSetType == DIMSE_DATASET_PRESENT)
    {
        DcmDataset* dataset = NULL;
        // should not happen
        cond = DIMSE_receiveDataSetInMemory(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_timeout), &presID, &dataset, NULL, NULL);
        if (cond.good())
        {
            _somiVLOG_INFO("Received N-GET Request:\n%s",
                DIMSE_dumpMessage(temp_str, rq.msg.NGetRQ, DIMSE_INCOMING, dataset, presID).c_str());
        }
        delete dataset;
        if (cond.bad())
            return cond;
    }
    else
    {
        _somiVLOG_INFO(
            "Received N-GET Request:\n%s", DIMSE_dumpMessage(temp_str, rq.msg.NGetRQ, DIMSE_INCOMING, NULL, presID).c_str());
    }

    std::string sopClass(rq.msg.NGetRQ.RequestedSOPClassUID);
    if (sopClass == UID_PrinterSOPClass)
    {
        // Print N-GET
        //		printerNGet(rq, rsp, rspDataset);
    }
    else if (sopClass == UID_UnifiedProcedureStepPushSOPClass)
    {
        rspDataset = new DcmDataset();
        upsNGet(db, rq.msg.NGetRQ.RequestedSOPInstanceUID, *rspDataset);
        if (cond.bad())
        {
            if (cond == NET_EC_InvalidSOPInstanceUID)
            {
                rsp.msg.NGetRSP.DimseStatus = STATUS_N_InvalidObjectInstance;
            }
            else
            {
                rsp.msg.NGetRSP.DimseStatus = STATUS_N_ProcessingFailure;
            }
            rsp.msg.NGetRSP.opts = 0;  // don't include affected SOP instance UID
            delete rspDataset;
            rspDataset = NULL;
        }
        else
        {
            rsp.msg.NGetRSP.DataSetType = DIMSE_DATASET_PRESENT;
        }
    }
    else
    {
        _somiVLOG_INFO("N-GET unsupported for SOP class '%s'", sopClass.c_str());
        rsp.msg.NGetRSP.DimseStatus = STATUS_N_NoSuchSOPClass;
    }
    DcmDataset* rspCommand = NULL;

    _somiVLOG_INFO("N-GET Rsp:\n%s", DIMSE_dumpMessage(temp_str, rsp.msg.NGetRSP, DIMSE_OUTGOING, rspDataset, presID).c_str());

    cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presID, &rsp, NULL, rspDataset, NULL, NULL, &rspCommand);

    if (rspCommand)
        delete rspCommand;
    if (rspDataset)
        delete rspDataset;

    return cond;
}

OFCondition RequestHandlerWorker::nsetSCP(
    DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID)
{
    std::string temp_str;

    // initialize response message
    T_DIMSE_Message rsp;
    rsp.CommandField = DIMSE_N_SET_RSP;
    rsp.msg.NSetRSP.MessageIDBeingRespondedTo = rq.msg.NSetRQ.MessageID;
    rsp.msg.NSetRSP.AffectedSOPClassUID[0] = 0;
    rsp.msg.NSetRSP.DimseStatus = STATUS_Success;
    rsp.msg.NSetRSP.AffectedSOPInstanceUID[0] = 0;
    rsp.msg.NSetRSP.DataSetType = DIMSE_DATASET_NULL;
    rsp.msg.NSetRSP.opts = 0;

    OFCondition cond = EC_Normal;
    DcmDataset* rqDataset = NULL;
    DcmDataset* rspDataset = NULL;

    getIncomingCallManager()->updateDescription(
        m_aeicProgressStatus.index(), std::string("N-SET, SOP Class UID: ") + rq.msg.NSetRQ.RequestedSOPClassUID);

    if (rq.msg.NSetRQ.DataSetType == DIMSE_DATASET_PRESENT)
    {
        cond = DIMSE_receiveDataSetInMemory(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_timeout), &presID, &rqDataset, NULL, NULL);
        if (cond.bad())
            return cond;
    }
    else
    {
        _somiLOG_WARN("NO DIMSE_DATASET");
        return EC_IllegalParameter;
    }

    // instance UID is provided by SCU
    OFStandard::strlcpy(rsp.msg.NSetRSP.AffectedSOPInstanceUID,
        rq.msg.NSetRQ.RequestedSOPInstanceUID,
        sizeof(rsp.msg.NSetRSP.AffectedSOPInstanceUID));

    rsp.msg.NSetRSP.opts = O_NSET_AFFECTEDSOPINSTANCEUID;

#if 0
// неясно почему это выключено, перепроверить
        OFStandard::strlcpy(rsp.msg.NSetRSP.AffectedSOPClassUID,
            rq.msg.NSetRQ.RequestedSOPClassUID,
            sizeof(rsp.msg.NSetRSP.AffectedSOPClassUID));
        rsp.msg.NSetRSP.opts |= O_NSET_AFFECTEDSOPCLASSUID;
#endif

    _somiVLOG_INFO(
        "Received N-SET Request:\n%s", DIMSE_dumpMessage(temp_str, rq.msg.NSetRQ, DIMSE_INCOMING, rqDataset, presID).c_str());

    std::string sopClass(rq.msg.NSetRQ.RequestedSOPClassUID);

    if (m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kReadWrite
        && m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kWriteOnly)
    {
        _somiVLOG_WARN("N-SET (%s) access denied please change ACL", sopClass.c_str());
        rsp.msg.NSetRSP.DimseStatus = STATUS_N_ProcessingFailure;
    }
    else if (sopClass == UID_ModalityPerformedProcedureStepSOPClass)
    {
        if (!rqDataset)
        {
            rsp.msg.NSetRSP.DimseStatus = STATUS_N_MissingAttribute;
            rsp.msg.NSetRSP.opts = 0;
        }
        else
        {
            cond = mppsNSet(db, rsp.msg.NSetRSP.AffectedSOPInstanceUID, rq.msg.NSetRQ, *rqDataset, rsp.msg.NSetRSP, rspDataset);
            if (cond.bad())
            {
                rsp.msg.NSetRSP.DimseStatus = STATUS_N_ProcessingFailure;
                rsp.msg.NSetRSP.opts = 0;
            }
        }
    }
    else if (sopClass == UID_UnifiedProcedureStepPushSOPClass)
    {
        cond = upsNSet(db, rsp.msg.NSetRSP.AffectedSOPInstanceUID, *rqDataset);
        if (cond.bad())
        {
            if (cond == NET_EC_InvalidSOPInstanceUID)
            {
                rsp.msg.NSetRSP.DimseStatus = STATUS_N_InvalidObjectInstance;
            }
            else
            {
                rsp.msg.NSetRSP.DimseStatus = STATUS_N_ProcessingFailure;
            }
            rsp.msg.NSetRSP.opts = 0;  // don't include affected SOP instance UID
        }
    }
    else if (sopClass == UID_BasicFilmSessionSOPClass)
    {
        // BFS N-SET
        //		filmSessionNSet(rq, rqDataset, rsp, rspDataset);
    }
    else if (sopClass == UID_BasicFilmBoxSOPClass)
    {
        // BFB N-SET
        //		filmBoxNSet(rq, rqDataset, rsp, rspDataset);
    }
    else if (sopClass == UID_BasicGrayscaleImageBoxSOPClass)
    {
        // BGIB N-SET
        //		imageBoxNSet(rq, rqDataset, rsp, rspDataset);
    }
    else
    {
        _somiVLOG_INFO("N-SET unsupported for SOP class '%s'", sopClass.c_str());
        rsp.msg.NSetRSP.DimseStatus = STATUS_N_NoSuchSOPClass;
    }

    DcmDataset* rspCommand = NULL;

    _somiVLOG_INFO(
        "N-SET Response:\n%s", DIMSE_dumpMessage(temp_str, rsp.msg.NSetRSP, DIMSE_OUTGOING, rspDataset, presID).c_str());

    cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presID, &rsp, NULL, rspDataset, NULL, NULL, &rspCommand);

    if (rspCommand)
        delete rspCommand;
    if (rqDataset)
        delete rqDataset;
    if (rspDataset)
        delete rspDataset;

    return cond;
}

OFCondition RequestHandlerWorker::nreportSCP(
    [[maybe_unused]] const DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID)
{
    std::string temp_str;
    OFCondition cond = EC_Normal;
    DcmDataset* rqDataset = NULL;

    T_DIMSE_Message rsp;
    rsp.CommandField = DIMSE_N_EVENT_REPORT_RSP;
    rsp.msg.NEventReportRSP.MessageIDBeingRespondedTo = rq.msg.NEventReportRQ.MessageID;
    rsp.msg.NEventReportRSP.DimseStatus = STATUS_Success;
    rsp.msg.NEventReportRSP.AffectedSOPInstanceUID[0] = 0;
    rsp.msg.NEventReportRSP.AffectedSOPClassUID[0] = 0;
    rsp.msg.NEventReportRSP.EventTypeID = rq.msg.NEventReportRQ.EventTypeID;
    rsp.msg.NEventReportRSP.DataSetType = DIMSE_DATASET_NULL;
    rsp.msg.NEventReportRSP.opts = O_NEVENTREPORT_EVENTTYPEID;

    getIncomingCallManager()->updateDescription(m_aeicProgressStatus.index(),
        std::string("N-EVENT-REPORT, SOP Class UID: ") + rq.msg.NEventReportRQ.AffectedSOPClassUID);

    if (rq.msg.NEventReportRQ.DataSetType == DIMSE_DATASET_PRESENT)
    {
        cond = DIMSE_receiveDataSetInMemory(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_timeout), &presID, &rqDataset, NULL, NULL);
        if (cond.bad())
            return cond;
    }

    _somiVLOG_INFO("Received N-EVENT-REPORT Request:\n%s",
        DIMSE_dumpMessage(temp_str, rq.msg.NEventReportRQ, DIMSE_INCOMING, rqDataset, presID).c_str());

    std::string sopClass(rq.msg.NEventReportRQ.AffectedSOPClassUID);

    std::string rspStatusMessage;
    DIC_US rspStatus = STATUS_Success;

    if (m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kReadWrite
        && m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kWriteOnly)
    {
        rspStatus = STATUS_N_ProcessingFailure;
        rspStatusMessage = "Access denied please change ACL";
    }
    else if (sopClass == UID_StorageCommitmentPushModelSOPClass)
    {
        // load transaction params from session
        std::string transactionUid;

        if (rqDataset)
        {
            rqDataset->findAndGetOFString(DCM_TransactionUID, transactionUid);
        }

        if (rqDataset && transactionUid.length())
        {
            std::string transParamStr;

            if (somi::data::getKeyValues()->getValue(transactionUid, transParamStr).good())
            {
                using namespace std::literals;

                somi::list transactionParams;

                transactionParams.Parse(transParamStr);

                if (transactionParams.Find("action"sv, "") == "proxy-commitment-scu")
                {
                    // N-REPORT for proxied commitment request

                    std::string origTransactionUid{ transactionParams.Find("transaction_uid"sv) };

                    _somiVLOG_INFO("Processing commitment N-EVENT-REPORT %s for proxied N-ACTION-RQ %s (%s)",
                        transactionUid.c_str(),
                        origTransactionUid.c_str(),
                        transParamStr.c_str());

                    OFCondition cond1 = getProxyRequestManager()->proxyCommitmentNReportRequest(
                        m_session, rq.msg.NEventReportRQ, *rqDataset, transactionParams);

                    if (cond1.bad())
                    {
                        rspStatus = STATUS_N_ProcessingFailure;
                        rspStatusMessage = "Failed to process N-EVENT-RQ " + transactionUid + " (orig. " + origTransactionUid
                            + "): " + cond1.text();
                    }
                }
                else
                {
                    std::string commitStudyUid{ transactionParams.Find("study_uid"sv) };
                    std::string commitStorageName{ transactionParams.Find("storage"sv) };
                    if (commitStudyUid.length() && commitStorageName.length())
                    {
                        DcmSequenceOfItems* failedSOPSequence = NULL;
                        OFCondition result = EC_IllegalCall;
                        somi::list successed, failed;

                        result = rqDataset->findAndGetSequence(DCM_FailedSOPSequence, failedSOPSequence);
                        if (failedSOPSequence != NULL)
                        {
                            DcmStack stack;
                            bool first = true;
                            /* iterate over all sequence items */
                            while (result.good() && failedSOPSequence->nextObject(stack, first /*intoSub*/).good())
                            {
                                DcmItem* ditem = OFstatic_cast(DcmItem*, stack.top());
                                if (ditem != NULL)
                                {
                                    std::string ReferencedSOPInstanceUID;
                                    Uint16 FailureReason = 0;

                                    ditem->findAndGetOFString(DCM_ReferencedSOPInstanceUID, ReferencedSOPInstanceUID);
                                    ditem->findAndGetUint16(DCM_FailureReason, FailureReason);

                                    if (ReferencedSOPInstanceUID.length())
                                    {
                                        failed.Add(ReferencedSOPInstanceUID, FailureReason, true);
                                    }
                                }
                            }
                        }
                        DcmSequenceOfItems* referencedSOPSequence = NULL;

                        result = rqDataset->findAndGetSequence(DCM_ReferencedSOPSequence, referencedSOPSequence);
                        if (referencedSOPSequence != NULL)
                        {
                            DcmStack stack;
                            bool first = true;
                            /* iterate over all sequence items */
                            while (result.good() && referencedSOPSequence->nextObject(stack, first /*intoSub*/).good())
                            {
                                DcmItem* ditem = OFstatic_cast(DcmItem*, stack.top());
                                if (ditem != NULL)
                                {
                                    std::string ReferencedSOPInstanceUID, ReferencedSOPClassUID;

                                    ditem->findAndGetOFString(DCM_ReferencedSOPInstanceUID, ReferencedSOPInstanceUID);
                                    ditem->findAndGetOFString(DCM_ReferencedSOPClassUID, ReferencedSOPClassUID);

                                    if (ReferencedSOPInstanceUID.length())
                                    {
                                        successed.Add(ReferencedSOPInstanceUID, "0", true);
                                    }
                                }
                            }
                        }

                        auto storage = getStorageManager()->getStorageByName(commitStorageName);

                        if (storage)
                        {
                            SomiStorageStudy* study = storage->getStudy(commitStudyUid, true);
                            if (study)
                            {
                                SomiStorageItemLocker lock(study, false, true, true);

                                if (!study->commitImages(transactionUid, successed, failed)
                                    || !study->commitFinish(transactionUid, 0))
                                {
                                    _somiLOG_ERR("Failed to commit this transaction");
                                    rspStatus = STATUS_N_ProcessingFailure;
                                }
                            }
                            else
                            {
                                _somiVLOG_ERR(
                                    "Failed to open dicom study '%s:%s'", commitStorageName.c_str(), commitStudyUid.c_str());
                                rspStatus = STATUS_N_ProcessingFailure;
                            }
                        }
                        else
                        {
                            _somiVLOG_ERR("Failed to lock dicom storage '%s'", commitStorageName.c_str());
                            rspStatus = STATUS_N_ProcessingFailure;
                        }
                    }
                    else
                    {
                        rspStatusMessage = "Failed to get study uid or storage name";
                        rspStatus = STATUS_N_ProcessingFailure;
                    }
                }
            }
            else
            {
                rspStatusMessage
                    = "Failed to load transaction " + transactionUid + " session parameters, may be session has been expired";
                rspStatus = STATUS_N_NoSuchObjectInstance;
            }
        }
        else
        {
            rspStatusMessage = "Transaction UID is missing or empty";
            rspStatus = STATUS_N_AttributeListError;
        }
    }
    else
    {
        _somiVLOG_WARN("N-EVENT-REPORT unsupported for SOP class '%s'", sopClass.c_str());
        rspStatus = STATUS_N_NoSuchSOPClass;
    }

    DcmDataset* statusDetail = NULL;
    if (rspStatus != STATUS_Success)
    {
        if (rspStatusMessage.length())
        {
            // todo: make a dicom set with explanation attribute
            _somiLOG_ERR(rspStatusMessage);
            statusDetail = new DcmDataset();
            statusDetail->putAndInsertOFStringArray(DCM_ErrorComment, rspStatusMessage);
        }
    }

    rsp.msg.NEventReportRSP.DimseStatus = rspStatus;

    _somiVLOG_INFO(
        "N-EVENT-REPORT:\n%s", DIMSE_dumpMessage(temp_str, rsp.msg.NEventReportRSP, DIMSE_OUTGOING, NULL, presID).c_str());

    OFCondition rsp_cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presID, &rsp, statusDetail, NULL, NULL, NULL, NULL);

    if (statusDetail)
        delete statusDetail;

    if (cond.good())
        cond = rsp_cond;

    if (rqDataset)
        delete rqDataset;

    return cond;
}

OFCondition RequestHandlerWorker::nactionSCP(
    DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID)
{
    std::string temp_str;
    OFCondition cond = EC_Normal;
    DcmDataset* rqDataset = nullptr;
    bool actionRSPSent = false;

    // initialize response message
    T_DIMSE_Message rsp;
    rsp.CommandField = DIMSE_N_ACTION_RSP;
    rsp.msg.NActionRSP.MessageIDBeingRespondedTo = rq.msg.NActionRQ.MessageID;
    rsp.msg.NActionRSP.AffectedSOPClassUID[0] = 0;
    rsp.msg.NActionRSP.DimseStatus = STATUS_Success;
    rsp.msg.NActionRSP.AffectedSOPInstanceUID[0] = 0;
    rsp.msg.NActionRSP.ActionTypeID = rq.msg.NActionRQ.ActionTypeID;
    rsp.msg.NActionRSP.DataSetType = DIMSE_DATASET_NULL;
    rsp.msg.NActionRSP.opts = O_NACTION_ACTIONTYPEID;

    getIncomingCallManager()->updateDescription(
        m_aeicProgressStatus.index(), std::string("N-ACTION, SOP Class UID: ") + rq.msg.NActionRQ.RequestedSOPClassUID);

    if (rq.msg.NActionRQ.DataSetType == DIMSE_DATASET_PRESENT)
    {
        cond = DIMSE_receiveDataSetInMemory(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_timeout), &presID, &rqDataset, NULL, NULL);
        if (cond.bad())
            return cond;
    }

    _somiVLOG_INFO("Received N-ACTION Request:\n%s",
        DIMSE_dumpMessage(temp_str, rq.msg.NActionRQ, DIMSE_INCOMING, rqDataset, presID).c_str());

    std::string sopClass(rq.msg.NActionRQ.RequestedSOPClassUID);

    if (m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kReadWrite
        && m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kReadOnly)
    {
        _somiLOG_WARN("N-ACTION access denied please change ACL");
        rsp.msg.NActionRSP.DimseStatus = STATUS_N_ProcessingFailure;
    }
    else if (sopClass == UID_StorageCommitmentPushModelSOPClass)
    {
        // COMMITMENT N-ACTION

        do
        {
            if (rqDataset == nullptr)
            {
                _somiLOG_ERR("Commitment request empty Request Dataset");
                rsp.msg.NActionRSP.DimseStatus = STATUS_N_MissingAttribute;
                break;
            }

            bool requestProxied = false, waitingForData = false;
            SomiProxyManager::index_type pentry;
            somi::data::object reqmo(rqDataset);
            DcmDataset eventDataset;
            std::string eventTransactionUID;

            if (getProxyManager()->isProxyRequest(sopClass, m_session, reqmo, pentry))
            {
                if (rqDataset->findAndGetOFStringArray(DCM_TransactionUID, eventTransactionUID).bad()
                    || eventTransactionUID.length() == 0)
                {
                    _somiLOG_ERR("Proxy-Commitment request empty Transaction UID");
                    rsp.msg.NActionRSP.DimseStatus = STATUS_N_MissingAttribute;
                    break;
                }

                requestProxied = true;
                cond = getProxyRequestManager()->proxyCommitmentNActionRequest(
                    pentry, m_session, rq.msg.NActionRQ, *rqDataset, eventDataset);

                if (cond.bad())
                {
                    if (cond == EC_WaitingForCommitmentData)
                    {
                        waitingForData = true;
                        _somiLOG_NOTICE("Commitment proxy: Waiting for N-REPORT-RQ in separate connection");
                    }
                    else
                    {
                        _somiVLOG_WARN("Proxy SCU failed with status: %s", cond.text());
                        rsp.msg.NActionRSP.DimseStatus = STATUS_N_UnrecognizedOperation;
                        break;
                    }
                }
                else
                {
                    std::ostringstream logstr;

                    eventDataset.print(logstr);
                    _somiVLOG_INFO("Commitment proxy received dataset: %s", logstr.str().c_str());
                }
            }
            else
            {
                if (m_aeLocalStorageCommitMode == somi::props::AeLocalEntry::StorageCommitMode::kDisabled)
                {
                    _somiLOG_WARN("Storage Commitment SCP disabled for this device");
                    rsp.msg.NActionRSP.DimseStatus = STATUS_N_UnrecognizedOperation;
                    break;
                }
                if (!rqDataset)
                {
                    _somiLOG_ERR("Commitment request empty Request Dataset");
                    rsp.msg.NActionRSP.DimseStatus = STATUS_N_MissingAttribute;
                    break;
                }
            }

            if (!strlen(rq.msg.NActionRQ.RequestedSOPInstanceUID))
            {
                _somiLOG_WARN("Commitment request NULL SOP Instance UID");
            }

            bool has_failed_uids = false;

            if (!requestProxied)
            {
#if 0
// непонятно зачем эти атрибуты, убрать ?
                const char* StorageMediaFileSetID = NULL;
                const char* StorageMediaFileSetUID = NULL;

                if (rqDataset->findAndGetString(DCM_StorageMediaFileSetID, StorageMediaFileSetID).bad()
                    || StorageMediaFileSetID == NULL)
                {
                    StorageMediaFileSetID = "";
                }

                if (rqDataset->findAndGetString(DCM_StorageMediaFileSetUID, StorageMediaFileSetUID).bad()
                    || StorageMediaFileSetUID == NULL)
                {
                    StorageMediaFileSetUID = "";
                }
#endif

                if (rqDataset->findAndGetOFStringArray(DCM_TransactionUID, eventTransactionUID).bad()
                    || eventTransactionUID.length() == 0)
                {
                    _somiLOG_WARN("Commitment request empty Transaction UID");
                    // well, lets pass it for now
                    // rsp.msg.NActionRSP.DimseStatus = STATUS_N_MissingAttribute;
                    // break;
                }

                DcmStack stack;

                DcmSequenceOfItems* successeded = new DcmSequenceOfItems(DCM_ReferencedSOPSequence);
                DcmSequenceOfItems* failed = new DcmSequenceOfItems(DCM_FailedSOPSequence);

                if (rqDataset->search(DCM_ReferencedSOPSequence, stack, ESM_fromHere, false) == EC_Normal)
                {
                    DcmSequenceOfItems* seq = reinterpret_cast<DcmSequenceOfItems*>(stack.top());
                    if (seq->card())
                    {
                        somi::list commitStudyList;

                        if (db.handleCommitmentRequest(seq, successeded, failed, &commitStudyList).bad())
                        {
                            rsp.msg.NActionRSP.DimseStatus = STATUS_N_ResourceLimitation;
                            break;
                        }
                        else
                        {
                            // set complete status if necessary
                            if (m_aeLocalCompleteStudyMode == -3)
                            {
                                std::string name1, value1;

                                commitStudyList.Start();
                                while (commitStudyList.Next(name1, value1))
                                {
                                    getDataProcessor()->taskCompleteStudy(m_aeLocalStorageName, name1, "", 0);
                                }
                            }
                        }
                    }
                    else
                    {
                        _somiLOG_ERR("Commitment request empty Request Dataset");
                        rsp.msg.NActionRSP.DimseStatus = STATUS_N_MissingAttribute;
                        break;
                    }
                }
                else
                {
                    _somiLOG_ERR("Commitment request NULL Request Dataset");
                    rsp.msg.NActionRSP.DimseStatus = STATUS_N_MissingAttribute;
                    break;
                }

                eventDataset.putAndInsertOFStringArray(DCM_TransactionUID, eventTransactionUID);

                if (successeded->card())
                {
                    eventDataset.insert(successeded, true);
                }
                else
                {
                    delete successeded;
                }

                if (failed->card())
                {
                    eventDataset.insert(failed, true);
                    has_failed_uids = true;
                }
                else
                {
                    delete failed;
                }
            }
            else
            {
                // inspect received by proxu scu data and look for sequence of the failed objects
                DcmStack stack;
                if (eventDataset.search(DCM_ReferencedSOPSequence, stack, ESM_fromHere, false) == EC_Normal)
                {
                    DcmSequenceOfItems* seq = reinterpret_cast<DcmSequenceOfItems*>(stack.top());
                    if (seq->card())
                    {
                        has_failed_uids = true;
                    }
                }
            }

            _somiVLOG_INFO("N-ACTION Response:\n%s",
                DIMSE_dumpMessage(temp_str, rsp.msg.NActionRSP, DIMSE_OUTGOING, NULL, presID).c_str());

            DcmDataset* rspCommand = NULL;
            cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presID, &rsp, NULL, NULL, NULL, NULL, &rspCommand);

            if (rspCommand)
                delete rspCommand;

            actionRSPSent = true;

            if (cond.bad())
            {
                break;
            }

            bool forceAsyncCommit = false;

            if ((requestProxied && !waitingForData)
                || (!requestProxied && m_aeLocalStorageCommitMode == somi::props::AeLocalEntry::StorageCommitMode::kSync))
            {
                T_DIMSE_Message eventRQ, eventRSP;

                eventRQ.CommandField = DIMSE_N_EVENT_REPORT_RQ;
                OFStandard::strlcpy(eventRQ.msg.NEventReportRQ.AffectedSOPClassUID,
                    UID_StorageCommitmentPushModelSOPClass,
                    sizeof(eventRQ.msg.NEventReportRQ.AffectedSOPClassUID));
                OFStandard::strlcpy(eventRQ.msg.NEventReportRQ.AffectedSOPInstanceUID,
                    UID_StorageCommitmentPushModelSOPInstance,
                    sizeof(eventRQ.msg.NEventReportRQ.AffectedSOPInstanceUID));
                eventRQ.msg.NEventReportRQ.DataSetType = DIMSE_DATASET_PRESENT;
                eventRQ.msg.NEventReportRQ.EventTypeID = has_failed_uids ? 2 : 1;
                eventRQ.msg.NEventReportRQ.MessageID = m_assoc->nextMsgID++;

                _somiVLOG_INFO("Send N-Event-Report Request:\n%s",
                    DIMSE_dumpMessage(temp_str, eventRQ.msg.NEventReportRQ, DIMSE_OUTGOING, &eventDataset, 0).c_str());

                cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presID, &eventRQ, NULL, &eventDataset, NULL, NULL);
                if (cond.bad())
                {
                    if (cond == DIMSE_SENDFAILED || cond == DUL_PEERABORTEDASSOCIATION || cond == DUL_PEERREQUESTEDRELEASE)
                    {
                        // it seems client closed connection and want to receive data asynchronously
                        forceAsyncCommit = true;
                    }
                    else
                    {
                        _somiVLOG_ERR("N-Event-Report failed to send request, %s", cond.text());
                        break;
                    }
                }

                if (!forceAsyncCommit)
                {
                    /* receive response */
                    cond = DIMSE_receiveCommand(
                        m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_timeout), &presID, &eventRSP, NULL);
                    if (cond.bad())
                    {
                        _somiVLOG_ERR("N-Event-Report failed to receive response, %s", cond.text());
                        break;
                    }

                    _somiVLOG_INFO("Received N-Event-Report Response:\n%s",
                        DIMSE_dumpMessage(temp_str, eventRSP.msg.NEventReportRSP, DIMSE_INCOMING, NULL, presID).c_str());

                    if (eventRSP.CommandField != DIMSE_N_EVENT_REPORT_RSP)
                    {
                        char buf1[256];
                        sprintf(
                            buf1, "Unexpected Response Command Field: 0x%x", static_cast<unsigned int>(eventRSP.CommandField));
                        cond = makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);

                        _somiVLOG_ERR("N-Event-Report response: %s", cond.text());
                        break;
                    }

                    if (eventRSP.msg.NEventReportRSP.MessageIDBeingRespondedTo != eventRQ.msg.NEventReportRQ.MessageID)
                    {
                        char buf1[256];
                        sprintf(buf1,
                            "Unexpected Response MsgId: %d (expected: %d)",
                            static_cast<int>(eventRSP.msg.CEchoRSP.MessageIDBeingRespondedTo),
                            static_cast<int>(eventRQ.msg.NEventReportRQ.MessageID));
                        cond = makeDcmnetCondition(DIMSEC_UNEXPECTEDRESPONSE, OF_error, buf1);

                        _somiVLOG_ERR("N-Event-Report response: %s", cond.text());
                        break;
                    }
                }
                //			*status = rsp.msg.CEchoRSP.DimseStatus;
            }

            if (!requestProxied
                && (forceAsyncCommit || m_aeLocalStorageCommitMode == somi::props::AeLocalEntry::StorageCommitMode::kAsync))
            {
                getCommitReportQueue()->sendCommit(eventTransactionUID, eventDataset, m_aeLocalAddress, m_aeRemoteAddress);
            }
            break;
        } while (true);
    }
    else
    {
        _somiVLOG_WARN("N-ACTION unsupported for SOP class '%s'", sopClass.c_str());
        rsp.msg.NActionRSP.DimseStatus = STATUS_N_NoSuchSOPClass;
    }

    if (!actionRSPSent)
    {
        _somiVLOG_INFO(
            "N-ACTION Response:\n%s", DIMSE_dumpMessage(temp_str, rsp.msg.NActionRSP, DIMSE_OUTGOING, NULL, presID).c_str());

        DcmDataset* rspCommand = NULL;
        OFCondition rsp_cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presID, &rsp, NULL, NULL, NULL, NULL, &rspCommand);

        if (rspCommand)
            delete rspCommand;

        if (cond.good())
            cond = rsp_cond;
    }

    if (rqDataset)
        delete rqDataset;

    return cond;
}

// MPPS
OFCondition RequestHandlerWorker::mppsNCreate([[maybe_unused]] const DcmQueryRetrieveDatabaseHandle& db,
    [[maybe_unused]] const std::string& SOPInstanceUID,
    [[maybe_unused]] const T_DIMSE_N_CreateRQ& rq,
    [[maybe_unused]] const DcmDataset& rqDataset,
    [[maybe_unused]] T_DIMSE_N_CreateRSP&,
    [[maybe_unused]] DcmDataset*&)
{
    return EC_Normal;
}

OFCondition RequestHandlerWorker::mppsNSet([[maybe_unused]] const DcmQueryRetrieveDatabaseHandle& db,
    [[maybe_unused]] const std::string& SOPInstanceUID,
    [[maybe_unused]] const T_DIMSE_N_SetRQ& rq,
    [[maybe_unused]] const DcmDataset& rqDataset,
    [[maybe_unused]] T_DIMSE_N_SetRSP&,
    [[maybe_unused]] DcmDataset*&)
{
    return EC_Normal;
}

OFCondition RequestHandlerWorker::mppsNDelete([[maybe_unused]] const DcmQueryRetrieveDatabaseHandle& db,
    [[maybe_unused]] const std::string& SOPInstanceUID,
    [[maybe_unused]] const T_DIMSE_N_DeleteRQ& rq,
    [[maybe_unused]] T_DIMSE_N_DeleteRSP&)
{
    return EC_Normal;
}

// UPS
OFCondition RequestHandlerWorker::upsNCreate(
    DcmQueryRetrieveDatabaseHandle& db, const std::string& SOPInstanceUID, DcmDataset& rqDataset)
{
    return db.upsCreateRequest(SOPInstanceUID, rqDataset);
}

OFCondition RequestHandlerWorker::upsNSet(
    DcmQueryRetrieveDatabaseHandle& db, const std::string& SOPInstanceUID, DcmDataset& rqDataset)
{
    return db.upsUpdateRequest(SOPInstanceUID, rqDataset);
}

OFCondition RequestHandlerWorker::upsNGet(
    DcmQueryRetrieveDatabaseHandle& db, const std::string& SOPInstanceUID, DcmDataset& rspDataset)
{
    return db.upsRetrieveRequest(SOPInstanceUID, rspDataset);
}

OFCondition RequestHandlerWorker::upsNDelete(DcmQueryRetrieveDatabaseHandle& db, const std::string& SOPInstanceUID)
{
    return db.upsDeleteRequest(SOPInstanceUID);
}

OFCondition RequestHandlerWorker::ncreateSCP(
    DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID)
{
    // initialize response message
    T_DIMSE_Message rsp;
    rsp.CommandField = DIMSE_N_CREATE_RSP;
    rsp.msg.NCreateRSP.MessageIDBeingRespondedTo = rq.msg.NCreateRQ.MessageID;
    rsp.msg.NCreateRSP.AffectedSOPClassUID[0] = 0;
    rsp.msg.NCreateRSP.DimseStatus = STATUS_Success;

    getIncomingCallManager()->updateDescription(
        m_aeicProgressStatus.index(), std::string("N-CREATE, SOP Class UID: ") + rq.msg.NCreateRQ.AffectedSOPClassUID);

    if (rq.msg.NCreateRQ.opts & O_NCREATE_AFFECTEDSOPINSTANCEUID)
    {
        // instance UID is provided by SCU
        OFStandard::strlcpy(rsp.msg.NCreateRSP.AffectedSOPInstanceUID,
            rq.msg.NCreateRQ.AffectedSOPInstanceUID,
            sizeof(rsp.msg.NCreateRSP.AffectedSOPInstanceUID));
    }
    else
    {
        // we generate our own instance UID
        dcmGenerateUniqueIdentifier(rsp.msg.NCreateRSP.AffectedSOPInstanceUID);
    }
    rsp.msg.NCreateRSP.opts = O_NCREATE_AFFECTEDSOPINSTANCEUID;
    OFStandard::strlcpy(rsp.msg.NCreateRSP.AffectedSOPClassUID,
        rq.msg.NCreateRQ.AffectedSOPClassUID,
        sizeof(rsp.msg.NCreateRSP.AffectedSOPClassUID));
    rsp.msg.NCreateRSP.opts |= O_NCREATE_AFFECTEDSOPCLASSUID;

    rsp.msg.NCreateRSP.DataSetType = DIMSE_DATASET_NULL;

    OFCondition cond = EC_Normal;
    DcmDataset* rqDataset = NULL;
    DcmDataset* rspDataset = NULL;

    if (rq.msg.NCreateRQ.DataSetType == DIMSE_DATASET_PRESENT)
    {
        cond = DIMSE_receiveDataSetInMemory(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_timeout), &presID, &rqDataset, NULL, NULL);
        if (cond.bad())
            return cond;
    }
    else
    {
        _somiLOG_WARN("NO DIMSE_DATASET");
        return EC_IllegalParameter;
    }

    dumpNMessage(rq, rqDataset, false);

    std::string sopClass(rq.msg.NCreateRQ.AffectedSOPClassUID);

    if (m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kReadWrite
        && m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kWriteOnly)
    {
        _somiVLOG_WARN("N-CREATE (%s) access denied please change ACL", sopClass.c_str());
        rsp.msg.NCreateRSP.DimseStatus = STATUS_N_ProcessingFailure;
    }
    else if (sopClass == UID_ModalityPerformedProcedureStepSOPClass)
    {
        if (!rqDataset)
        {
            rsp.msg.NCreateRSP.DimseStatus = STATUS_N_MissingAttribute;
            rsp.msg.NCreateRSP.opts = 0;
        }
        else
        {
            cond = mppsNCreate(
                db, rsp.msg.NCreateRSP.AffectedSOPInstanceUID, rq.msg.NCreateRQ, *rqDataset, rsp.msg.NCreateRSP, rspDataset);
            if (cond.bad())
            {
                rsp.msg.NCreateRSP.DimseStatus = STATUS_N_ProcessingFailure;
                rsp.msg.NCreateRSP.opts = 0;
            }
        }
    }
    else if (sopClass == UID_UnifiedProcedureStepPushSOPClass)
    {
        cond = upsNCreate(db, rsp.msg.NCreateRSP.AffectedSOPInstanceUID, *rqDataset);
        if (cond.bad())
        {
            if (cond == NET_EC_InvalidSOPInstanceUID)
            {
                rsp.msg.NCreateRSP.DimseStatus = STATUS_N_InvalidObjectInstance;
            }
            else
            {
                rsp.msg.NCreateRSP.DimseStatus = STATUS_N_ProcessingFailure;
            }
            rsp.msg.NCreateRSP.opts = 0;  // don't include affected SOP instance UID
        }
    }
    else if (sopClass == UID_BasicFilmSessionSOPClass)
    {
        // BFS N-CREATE
        //		filmSessionNCreate(rqDataset, rsp, rspDataset);
    }
    else if (sopClass == UID_BasicFilmBoxSOPClass)
    {
        // BFB N-CREATE
        //		filmBoxNCreate(rqDataset, rsp, rspDataset);
    }
    else if (sopClass == UID_PresentationLUTSOPClass)
    {
        // P-LUT N-CREATE
        //		presentationLUTNCreate(rqDataset, rsp, rspDataset);
    }
    else
    {
        _somiVLOG_INFO("error: N-CREATE unsupported for SOP class '%s'", sopClass.c_str());
        rsp.msg.NCreateRSP.DimseStatus = STATUS_N_NoSuchSOPClass;
        rsp.msg.NCreateRSP.opts = 0;  // don't include affected SOP instance UID
    }

    DcmDataset* rspCommand = NULL;
    dumpNMessage(rsp, rspDataset, true);
    cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presID, &rsp, NULL, rspDataset, NULL, NULL, &rspCommand);

    if (rspCommand)
        delete rspCommand;
    if (rqDataset)
        delete rqDataset;
    if (rspDataset)
        delete rspDataset;

    return cond;
}

OFCondition RequestHandlerWorker::ndeleteSCP(
    DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID)
{
    // initialize response message
    T_DIMSE_Message rsp;
    rsp.CommandField = DIMSE_N_DELETE_RSP;
    rsp.msg.NDeleteRSP.MessageIDBeingRespondedTo = rq.msg.NDeleteRQ.MessageID;
    rsp.msg.NDeleteRSP.AffectedSOPClassUID[0] = 0;
    rsp.msg.NDeleteRSP.DimseStatus = STATUS_Success;
    rsp.msg.NDeleteRSP.AffectedSOPInstanceUID[0] = 0;
    rsp.msg.NDeleteRSP.DataSetType = DIMSE_DATASET_NULL;
    rsp.msg.NDeleteRSP.opts = 0;

    getIncomingCallManager()->updateDescription(
        m_aeicProgressStatus.index(), std::string("N-DELETE, SOP Class UID: ") + rq.msg.NDeleteRQ.RequestedSOPClassUID);

    OFCondition cond = EC_Normal;
    if (rq.msg.NDeleteRQ.DataSetType == DIMSE_DATASET_PRESENT)
    {
        // should not happen
        DcmDataset* dataset = NULL;
        cond = DIMSE_receiveDataSetInMemory(
            m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_timeout), &presID, &dataset, NULL, NULL);
        if (cond.good())
        {
            dumpNMessage(rq, dataset, false);
        }
        delete dataset;
        if (cond.bad())
            return cond;
    }
    else
    {
        dumpNMessage(rq, NULL, false);
    }

    std::string sopClass(rq.msg.NDeleteRQ.RequestedSOPClassUID);

    if (m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kReadWrite
        && m_aeclAccessMode != somi::props::AeACLEntry::AccessMode::kWriteOnly)
    {
        _somiVLOG_WARN("N-DELETE (%s) access denied please change ACL", sopClass.c_str());
        rsp.msg.NDeleteRSP.DimseStatus = STATUS_N_ProcessingFailure;
    }
    else if (sopClass == UID_ModalityPerformedProcedureStepSOPClass)
    {
        cond = mppsNDelete(db, rq.msg.NDeleteRQ.RequestedSOPInstanceUID, rq.msg.NDeleteRQ, rsp.msg.NDeleteRSP);
        if (cond.bad())
        {
            rsp.msg.NDeleteRSP.DimseStatus = STATUS_N_ProcessingFailure;
            rsp.msg.NDeleteRSP.opts = 0;
        }
    }
    else if (sopClass == UID_UnifiedProcedureStepPushSOPClass)
    {
        cond = upsNDelete(db, rq.msg.NDeleteRQ.RequestedSOPInstanceUID);
        if (cond.bad())
        {
            if (cond == NET_EC_InvalidSOPInstanceUID)
            {
                rsp.msg.NDeleteRSP.DimseStatus = STATUS_N_InvalidObjectInstance;
            }
            else
            {
                rsp.msg.NDeleteRSP.DimseStatus = STATUS_N_ProcessingFailure;
            }
            rsp.msg.NDeleteRSP.opts = 0;  // don't include affected SOP instance UID
        }
    }
    else if (sopClass == UID_BasicFilmSessionSOPClass)
    {
        // BFS N-DELETE
        //		filmSessionNDelete(rq, rsp);
    }
    else if (sopClass == UID_BasicFilmBoxSOPClass)
    {
        // BFB N-DELETE
        //		filmBoxNDelete(rq, rsp);
    }
    else if (sopClass == UID_PresentationLUTSOPClass)
    {
        // P-LUT N-DELETE
        //		presentationLUTNDelete(rq, rsp);
    }
    else
    {
        _somiVLOG_INFO("error: N-DELETE unsupported for SOP class '%s'", sopClass.c_str());
        rsp.msg.NDeleteRSP.DimseStatus = STATUS_N_NoSuchSOPClass;
    }

    DcmDataset* rspCommand = NULL;
    dumpNMessage(rsp, NULL, true);
    cond = DIMSE_sendMessageUsingMemoryData(m_assoc, presID, &rsp, NULL, NULL, NULL, NULL, &rspCommand);
    if (rspCommand)
        delete rspCommand;
    return cond;
}

OFCondition RequestHandlerWorker::dispatch(DcmQueryRetrieveDatabaseHandle& db, bool correctUIDPadding)
{
    OFCondition cond = EC_Normal;
    T_DIMSE_Message msg;
    T_DIMSE_Command prevCmd = DIMSE_NOTHING;
    T_ASC_PresentationContextID presID;
    std::set<std::string> lstStudiesUIDs;
    DcmDataset* statusDetail = NULL;

    // это можно сделать потому что СОМИ всегда передает в DCMTK экземпляр своего соединения
    somi::net::Connection* con = dynamic_cast<somi::net::Connection*>(DUL_getTransportConnection(m_assoc->DULassociation));

    // прописываем соединению функцию проверки возможности ожидания
    if (con)
    {
        con->onContinue(
            [this]([[maybe_unused]] const somi::net::Connection& con_, [[maybe_unused]] unsigned long waittime) -> bool
            {
                return !cancelled();
            });
    }

    _somiVLOG_INFO("Storage '%s' is opened, receiving command...", m_aeLocalStorageName.c_str());

    // цикл обработки входящих DIMSE команд
    while (cond.good() && !cancelled())
    {
        // firstLoop = false;
        cond = DIMSE_receiveCommand(m_assoc, DIMSE_NONBLOCKING, static_cast<int>(m_timeout), &presID, &msg, &statusDetail);

        // if the command which was received has extra status
        // detail information, dump this information
        if (statusDetail != NULL)
        {
            std::stringstream stream_stdetails;
            stream_stdetails << DcmObject::PrintHelper(*statusDetail);
            _somiLOG_WARN(stream_stdetails.str());
        }

        /* did peer release, abort, or do we have a valid message ? */
        if (cond.good())
        {
            /* process command */
            switch (msg.CommandField)
            {
                case DIMSE_C_ECHO_RQ:
                    cond = echoSCP(db, &msg.msg.CEchoRQ, presID);
                    if (cond.good())
                    {
                        m_nGoodCEchoRequests++;
                    }
                    else
                    {
                        m_nBadCEchoRequests++;
                    }
                    if (prevCmd != DIMSE_C_ECHO_RQ)
                    {
                        getAccessLogger()->OnDicomAccess(m_session, "C-Echo-RQ", cond.good());
                    }
                    break;
                case DIMSE_C_STORE_RQ:
                    cond = storeSCP(db, &msg.msg.CStoreRQ, presID, correctUIDPadding, &lstStudiesUIDs);
                    if (cond.good())
                    {
                        m_nGoodCStoreRequests++;
                    }
                    else
                    {
                        m_nBadCStoreRequests++;
                    }
                    if (prevCmd != DIMSE_C_STORE_RQ)
                    {
                        getAccessLogger()->OnDicomAccess(m_session, "C-Store-RQ", cond.good());
                    }
                    break;

                case DIMSE_C_FIND_RQ:
                    cond = findSCP(db, &msg.msg.CFindRQ, presID);
                    if (cond.good())
                    {
                        m_nGoodCFindRequests++;
                    }
                    else
                    {
                        m_nBadCFindRequests++;
                    }
                    // prevent logging of annoying qido-rs c-find requests
                    if (m_aeLocalIndex.has_value())
                    {
                        getAccessLogger()->OnDicomAccess(m_session, "C-Find-RQ", cond.good());
                    }
                    break;

                case DIMSE_C_MOVE_RQ:
                    cond = moveSCP(db, &msg.msg.CMoveRQ, presID);
                    if (cond.good())
                    {
                        m_nGoodCMoveRequests++;
                    }
                    else
                    {
                        m_nBadCMoveRequests++;
                    }
                    getAccessLogger()->OnDicomAccess(m_session, "C-Move-RQ", cond.good());
                    break;
                case DIMSE_C_GET_RQ:
                    cond = getSCP(db, &msg.msg.CGetRQ, presID);  //, *dbHandle);
                    getAccessLogger()->OnDicomAccess(m_session, "C-Get-RQ", cond.good());
                    break;
                case DIMSE_N_SET_RQ:
                    cond = nsetSCP(db, msg, presID);
                    if (prevCmd != DIMSE_N_SET_RQ)
                    {
                        getAccessLogger()->OnDicomAccess(m_session, "N-Set-RQ", cond.good());
                    }
                    break;
                case DIMSE_N_GET_RQ:
                    cond = ngetSCP(db, msg, presID);  //, *dbHandle);
                    if (prevCmd != DIMSE_N_GET_RQ)
                    {
                        getAccessLogger()->OnDicomAccess(m_session, "N-Get-RQ", cond.good());
                    }
                    break;
                case DIMSE_N_ACTION_RQ:
                    cond = nactionSCP(db, msg, presID);
                    if (prevCmd != DIMSE_N_ACTION_RQ)
                    {
                        getAccessLogger()->OnDicomAccess(m_session, "N-Action-RQ", cond.good());
                    }
                    break;
                case DIMSE_N_CREATE_RQ:
                    cond = ncreateSCP(db, msg, presID);
                    if (prevCmd != DIMSE_N_CREATE_RQ)
                    {
                        getAccessLogger()->OnDicomAccess(m_session, "N-Create-RQ", cond.good());
                    }
                    break;
                case DIMSE_N_DELETE_RQ:
                    cond = ndeleteSCP(db, msg, presID);
                    if (prevCmd != DIMSE_N_DELETE_RQ)
                    {
                        getAccessLogger()->OnDicomAccess(m_session, "N-Delete-RQ", cond.good());
                    }
                    break;
                case DIMSE_C_CANCEL_RQ:
                    /* This is a late cancel request, just ignore it */
                    _somiLOG_INFO("dispatch: late C-CANCEL-RQ, ignoring");
                    if (prevCmd != DIMSE_C_CANCEL_RQ)
                    {
                        getAccessLogger()->OnDicomAccess(m_session, "C-Cancel-RQ", true);
                    }
                    break;
                case DIMSE_N_EVENT_REPORT_RQ:
                    cond = nreportSCP(db, msg, presID);
                    if (prevCmd != DIMSE_N_EVENT_REPORT_RQ)
                    {
                        getAccessLogger()->OnDicomAccess(m_session, "N-Report-RQ", true);
                    }
                    break;
                default:
                    /* we cannot handle this kind of message */
                    cond = DIMSE_BADCOMMANDTYPE;
                    _somiVLOG_ERR("Cannot handle command: 0x%x", static_cast<unsigned int>(msg.CommandField));

                    dumpNMessage(msg, NULL, false);

                    /* the condition will be returned, the caller will abort the association. */
                    getAccessLogger()->OnDicomAccess(m_session, "Bad-Command-RQ", cond.good());
            }
            prevCmd = msg.CommandField;
        }
        else if ((cond == DUL_PEERREQUESTEDRELEASE) || (cond == DUL_PEERABORTEDASSOCIATION))
        {
            // association gone
            _somiVLOG_INFO("Peer requested release/abort (%s)", cond.text());
        }
        else
        {
            // the condition will be returned, the caller will abort the assosiation.
            _somiVLOG_ERR("Bad condition on receive command (%s)", cond.text());
        }

        // check if we need to try to complete study
        if (m_aeLocalCompleteStudyMode >= 0 && lstStudiesUIDs.size())
        {
            for (const auto& uid : lstStudiesUIDs)
            {
                getDataProcessor()->taskCompleteStudy(m_aeLocalStorageName, uid, "", m_aeLocalCompleteStudyMode);
            }
            lstStudiesUIDs.clear();
        }
    }

    // это можно сделать потому что СОМИ всегда передает в DCMTK экземпляр своего соединения
    con = dynamic_cast<somi::net::Connection*>(DUL_getTransportConnection(m_assoc->DULassociation));

    // это нужно сделать так как вышепрописанная функция имеет ограниченную область жизни
    if (con)
    {
        con->onContinue(nullptr);
    }

    // Association done
    return cond;
}

OFCondition RequestHandlerWorker::handleAssociation(DcmQueryRetrieveDatabaseHandle& db, bool correctUIDPadding)
{
    OFCondition cond = EC_Normal;

    /* now do the real work */
    cond = dispatch(db, correctUIDPadding);

    return cond;
}

/* Association negotiation */
void RequestHandlerWorker::refuseAnyStorageContexts()
{
    int i;
    T_ASC_PresentationContextID pid;

    for (i = 0; i < numberOfDcmAllStorageSOPClassUIDs; i++)
    {
        pid = ASC_findAcceptedPresentationContextID(m_assoc, dcmAllStorageSOPClassUIDs[i]);
        if (pid != 0)
        {
            /* refuse */
            ASC_refusePresentationContext(m_assoc->params, pid, ASC_P_USERREJECTION);
        }
    }
}

bool RequestHandlerWorker::hasAnyStorageContexts() const
{
    OFCondition result = EC_Normal;
    T_ASC_PresentationContext pc;

    if (!m_assoc)
        return false;

    int numContexts = ASC_countPresentationContexts(m_assoc->params);

    // traverse list of presentation contexts
    for (int i = 0; i < numContexts; ++i)
    {
        // retrieve presentation context
        result = ASC_getPresentationContext(m_assoc->params, i, &pc);
        if (result.good())
        {
            if (getSOPClassManager()->isStorageClass(pc.abstractSyntax))
                return true;
        }
        else
        {
            // ?
        }
    }
    return false;
}

OFCondition RequestHandlerWorker::refuseAssociation(T_ASC_Association** assoc, DE_RefuseReason reason)
{
    std::string temp_str;
    OFCondition cond = EC_Normal;
    T_ASC_RejectParameters rej;

    if (infoLevelVerbosity())
    {
        switch (reason)
        {
            case DE_TooManyAssociations:
                temp_str = "too many associations";
                break;
            case DE_CannotFork:
                temp_str = "cannot fork";
                break;
            case DE_BadAppContext:
                temp_str = "bad application context";
                break;
            case DE_CallingAeTitleNotRecognized:
                temp_str = "calling AE title not recognized";
                break;
            case DE_CalledAETitleNotRecognized:
                temp_str = "called AE title not recognized";
                break;
            case DE_NoImplementationClassUid:
                temp_str = "no implementation class UID provided";
                break;
            case DE_NoAcceptableContexts:
                temp_str = "no acceptable presentation contexts";
                break;
            case DE_InternalError:
                temp_str = "internal error";
                break;
            case DE_Disabled:
                temp_str = "called AE title is disabled";
                break;
            case DE_Forced:
                temp_str = "forced by called AE title settings";
                break;
            case DE_NoReason:
                temp_str = "unknown reason";
                break;
            default:
                temp_str = "???";
                break;
        }
        _somiVLOG_WARN("Refusing Association (%s) called AE: %s, calling AE: %s, calling host: %s",
            temp_str.c_str(),
            m_session.calledAE().c_str(),
            m_session.callingAE().c_str(),
            m_session.callingHost().c_str());
    }

    switch (reason)
    {
        case DE_TooManyAssociations:
            rej.result = ASC_RESULT_REJECTEDTRANSIENT;
            rej.source = ASC_SOURCE_SERVICEPROVIDER_PRESENTATION_RELATED;
            rej.reason = ASC_REASON_SP_PRES_LOCALLIMITEXCEEDED;
            break;
        case DE_CannotFork:
            rej.result = ASC_RESULT_REJECTEDPERMANENT;
            rej.source = ASC_SOURCE_SERVICEPROVIDER_PRESENTATION_RELATED;
            rej.reason = ASC_REASON_SP_PRES_TEMPORARYCONGESTION;
            break;
        case DE_BadAppContext:
            rej.result = ASC_RESULT_REJECTEDTRANSIENT;
            rej.source = ASC_SOURCE_SERVICEUSER;
            rej.reason = ASC_REASON_SU_APPCONTEXTNAMENOTSUPPORTED;
            break;
        case DE_CallingAeTitleNotRecognized:
            rej.result = ASC_RESULT_REJECTEDPERMANENT;
            rej.source = ASC_SOURCE_SERVICEUSER;
            rej.reason = ASC_REASON_SU_CALLINGAETITLENOTRECOGNIZED;
            break;
        case DE_CalledAETitleNotRecognized:
            rej.result = ASC_RESULT_REJECTEDPERMANENT;
            rej.source = ASC_SOURCE_SERVICEUSER;
            rej.reason = ASC_REASON_SU_CALLEDAETITLENOTRECOGNIZED;
            break;
        case DE_Disabled:
            rej.result = ASC_RESULT_REJECTEDPERMANENT;
            rej.source = ASC_SOURCE_SERVICEUSER;
            rej.reason = ASC_REASON_SU_CALLEDAETITLENOTRECOGNIZED;
            break;
        case DE_Forced:
        case DE_NoAcceptableContexts:
        case DE_NoImplementationClassUid:
        case DE_InternalError:
        case DE_NoReason:
        default:
            rej.result = ASC_RESULT_REJECTEDPERMANENT;
            rej.source = ASC_SOURCE_SERVICEUSER;
            rej.reason = ASC_REASON_SU_NOREASON;
            break;
    }

    cond = ASC_rejectAssociation(*assoc, &rej);

    if (cond.bad())
    {
        _somiVLOG_ERR("Association Reject Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
    }

    cond = ASC_dropAssociation(*assoc);
    if (cond.bad())
    {
        _somiVLOG_ERR("Cannot Drop Association: %s", DimseCondition::dump(temp_str, cond).c_str());
    }
    cond = ASC_destroyAssociation(assoc);
    if (cond.bad())
    {
        _somiVLOG_ERR("Cannot Destroy Association: %s", DimseCondition::dump(temp_str, cond).c_str());
    }

    return cond;
}

OFCondition RequestHandlerWorker::negotiateAssociation()
{
    OFCondition cond = EC_Normal;
    std::string temp_str;

    _somiVLOG_DEBUG("Negotiating:\n%s", ASC_dumpParameters(temp_str, m_assoc->params, ASC_ASSOC_RQ).c_str());

    if (!m_assoc->params
        || getSOPClassManager()
               ->acceptAllRoles(
                   m_session, m_aeLocalIndex, m_aeRemoteIndex, *(m_assoc->params), m_aeclAccessMode, acceptUnknownSOPClasses())
               .bad())
    {
    }

#if 0
    /*
    * Enforce RSNA'93 Demonstration Requirements about only
    * accepting a context for MOVE if a context for FIND is also present.
    */

    for (i=0; i<(int)DIM_OF(queryRetrievePairs); i++)
    {
        movepid = ASC_findAcceptedPresentationContextID(m_assoc,
                  queryRetrievePairs[i].moveSyntax);
        if (movepid != 0)
        {
            findpid = ASC_findAcceptedPresentationContextID(m_assoc,
                      queryRetrievePairs[i].findSyntax);
            if (findpid == 0)
            {
                if (m_acl->requireFindForMove())
                {
                    /* refuse the move */
                    ASC_refusePresentationContext(m_assoc->params,
                                                  movepid, ASC_P_USERREJECTION);
                }
                else
                {
                    _somiLOG_WARN("Move PresCtx but no Find (accepting for now)");
                }
            }
        }
    }
#endif

    return cond;
}

// DICOM TCP Service Manager
RequestHandler::RequestHandler(unsigned int max_workers, unsigned int max_connections)
: somi::parallel::activemanager(max_workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_DICOMCOMMANDHANDLERMANAGER_LOG)
{
    _somiLOG_WARN("Starting DICOM Request Manager");

    m_time_check_slow_workers = 0;

    m_limit = max_connections;
}

RequestHandler::~RequestHandler(void)
{
    size_t n = m_incomings.size();

    if (n)
    {
        _somiVLOG_WARN("Shutting down %u queued incoming dicom connections", static_cast<unsigned int>(n));
    }

    _somiLOG_WARN("Stopping DICOM Request Manager");
}

// cppcheck-suppress unusedPrivateFunction
void RequestHandler::dumpQueue()
{
    std::map<std::string, int> s;

    enumWorkers(
        [&s](const auto& worker_) -> bool
        {
            const RequestHandlerWorker& w = static_cast<const RequestHandlerWorker&>(worker_);
            std::string n = w.getLogPrefix();
            if (s.find(n) == s.end())
            {
                s[n] = 0;
            }
            else
            {
                s[n]++;
            }
            return true;
        });

    {
        auto locker = acquireManagerWriteLock();

        for (const auto& ptr : m_incomings)
        {
            std::string n = std::string("{") + ptr->m_session.callingHost() + "}->" + "{" + ptr->m_session.calledAE() + ":"
                + i2ostr(ptr->m_session.calledPort());
            if (ptr->m_session.calledHost().length())
                n += std::string(":") + ptr->m_session.calledHost();

            n += "}";
            if (s.find(n) == s.end())
            {
                s[n] = 0;
            }
            else
            {
                s[n]++;
            }
        }
    }

    for (const auto& [con_name, con_num] : s)
    {
        _somiVLOG_WARN("%d active connections from %s", con_num, con_name.c_str());
    }
}

void RequestHandler::manage()
{
    somi::parallel::activemanager::manage();

    time_t now = time(NULL);
    if (now > m_time_check_slow_workers)
    {
        const int limit_sec = REQUEST_HANDLER_WORKER_TIME_LIMIT;
        auto num_slow_workers = getNumSlowWorkers(limit_sec);

        if (num_slow_workers)
        {
            _somiVLOG_WARN("%u of %u DICOM request handlers are running > %d secs!",
                static_cast<unsigned int>(num_slow_workers),
                m_last_known_number_of_workers,
                limit_sec);
        }
        m_time_check_slow_workers = now + limit_sec + 10;
    }
}

std::unique_ptr<somi::worker> RequestHandler::makeNextWorker(somi::worker::worker_id_t id)
{
    for (auto it = m_incomings.begin(); it != m_incomings.end();)
    {
        std::unique_ptr<RequestHandlerWorker> worker_ = std::make_unique<RequestHandlerWorker>(id);
        chainLog(*worker_);
        worker_->setLogChainId((*it)->m_session.cid());

        auto con_ptr = (*it)->m_con.get();
        if (worker_->open((*it)->m_session, std::move((*it)->m_con)).bad())
        {
            _somiVLOG_ERR("Failed to open worker thread for incoming request - name=%s port=%d con=%p workers=%u",
                (*it)->m_session.calledAE().c_str(),
                (*it)->m_session.calledPort(),
                reinterpret_cast<void*>(con_ptr),
                m_last_known_number_of_workers);

            // temp workaround: remove 'bad' connection from the queue
            it = m_incomings.erase(it);
            continue;
        }

        it = m_incomings.erase(it);

        return worker_;
    }

    return nullptr;
}

bool RequestHandler::processRequest(std::unique_ptr<RequestHandlerWorkerParams> params)
{
    {
        auto locker = acquireManagerWriteLock();

        if (m_incomings.size() > m_limit)
        {
            _somiVLOG_WARN(
                "Alarm! Limit for number (%d) of DICOM TCP incoming connections is exceeded!", static_cast<int>(m_limit));
            // locker.unlock();
            // dumpQueue();
            return false;
        }

        m_incomings.push_back(std::move(params));
    }

    wakeUpManager();

    return true;
}

bool RequestHandler::cancelRequest(uint64_t cid)
{
    somiVLOG_WARN("User requested to cancel association (worker #%" PRIu64 ")", cid);

    bool r = cancelWorker(cid);

    if (r)
    {
        somiVLOG_WARN("Association CID %" PRIu64 " was cancelled.", cid);
    }
    else
        somiVLOG_WARN("Failed to cancel association %" PRIu64, cid);

    return r;
}

}
}
