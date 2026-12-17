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

#ifndef NSSOMI_IPC_MESSENGER_H
#define NSSOMI_IPC_MESSENGER_H

#include <dcmtk/ofstd/ofcond.h>

#include <somi/dataobj.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>

#include <memory>
#include <list>

class SomiIPCMessageSender;
class SomiIPCMessageReceiver;
class SomiIPCClient;
class SomiIPCEvent;

#define ACTSTAT2MSG(x) (x == rasOK ? "OK" : (x == rasFailed ? "FAIL" : "SKIP"))

class SomiIPCMessengerInterface
{
public:
    enum ipcRequestResultStatus
    {
        irs_failed = -1,
        irs_avail = 0,
        irs_notavail,
        irs_waiting
    };

    virtual ~SomiIPCMessengerInterface()
    {
    }

    virtual ipcRequestResultStatus requestStringFromHL7Source([[maybe_unused]] const std::string& storageName,
        [[maybe_unused]] const std::string& studyUid,
        [[maybe_unused]] const std::string& reqname,
        [[maybe_unused]] int idx,
        [[maybe_unused]] unsigned int timeout,
        [[maybe_unused]] std::string& result,
        [[maybe_unused]] const somi::data::object* mo = nullptr,
        [[maybe_unused]] std::string* refuid = nullptr,
        [[maybe_unused]] unsigned int* delay_time = nullptr)
    {
        return irs_failed;
    }

    // notifications
    virtual void notifyNewStudy([[maybe_unused]] const somi::net::DicomSession& session,
        [[maybe_unused]] const std::string& studyUid,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] const somi::data::object* mo = nullptr)
    {
    }

    virtual void notifyDuplicateStudy([[maybe_unused]] const somi::net::DicomSession& session,
        [[maybe_unused]] const std::string& studyUid,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] const somi::data::object* mo = nullptr)
    {
    }

    virtual void notifyNewSR([[maybe_unused]] const somi::net::DicomSession& session,
        [[maybe_unused]] const std::string& studyUid,
        [[maybe_unused]] const std::string& instanceUid,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] const somi::data::object* mo = nullptr)
    {
    }

    virtual void notifyCompleteStudy([[maybe_unused]] const somi::net::DicomSession& session,
        [[maybe_unused]] const std::string& studyUid,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] unsigned long num_images,
        [[maybe_unused]] const somi::data::object* mo = nullptr)
    {
    }

    virtual void notifyStudySent([[maybe_unused]] const std::string& studyUid,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] const std::string& remoteUid,
        [[maybe_unused]] const std::string& logUid)
    {
    }

    virtual void notifyStudyRouted([[maybe_unused]] const std::string& studyUid,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] const std::string& routeUid,
        [[maybe_unused]] unsigned int transfer_status)
    {
    }

    virtual void notifyCStoreSCP([[maybe_unused]] const somi::net::DicomSession& session,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] const std::string& sop_class_uid,
        [[maybe_unused]] const std::string& sop_instance_uid)
    {
    }

    virtual void notifyCEchoSCP(
        [[maybe_unused]] const somi::net::DicomSession& session, [[maybe_unused]] const std::string& storage)
    {
    }

    virtual void notifyCFindSCP(
        [[maybe_unused]] const somi::net::DicomSession& session, [[maybe_unused]] const std::string& storage)
    {
    }

    virtual void notifyCMoveSCP(
        [[maybe_unused]] const somi::net::DicomSession& session, [[maybe_unused]] const std::string& storage)
    {
    }

    virtual void notifyNewHL7([[maybe_unused]] const somi::net::HL7Session& session,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] const std::string& mcid,
        [[maybe_unused]] const std::string& hl7_message)
    {
    }

    virtual void notifyNewORU([[maybe_unused]] const somi::net::HL7Session& session,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] const std::string& mcid,
        [[maybe_unused]] const std::string& hl7_file_name)
    {
    }

    virtual void notifyCustomEvent([[maybe_unused]] const somi::net::DicomSession& session,
        [[maybe_unused]] const std::string& recipient,
        [[maybe_unused]] const std::string& eventName,
        [[maybe_unused]] const std::string& studyUid,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] const somi::data::object* mo = nullptr)
    {
    }

    virtual void notifyCustomEvent([[maybe_unused]] const std::string& event_name,
        [[maybe_unused]] const std::string& event_uid,
        [[maybe_unused]] const std::string& inreplyto_uid,
        [[maybe_unused]] const std::string& event_body,
        [[maybe_unused]] const std::string& sender,
        [[maybe_unused]] const std::string& recipient,
        [[maybe_unused]] unsigned int event_timeout,
        [[maybe_unused]] std::string event_flags,
        [[maybe_unused]] std::unordered_map<std::string, std::string> data,
        [[maybe_unused]] const std::string& mo_name,
        [[maybe_unused]] const somi::data::object* mo = nullptr)
    {
    }

    virtual void notifySwitchRouteChannel([[maybe_unused]] const std::string& routeUid,
        [[maybe_unused]] int channel,
        [[maybe_unused]] const std::string& prev_ae,
        [[maybe_unused]] const std::string& prev_host,
        [[maybe_unused]] int prev_port,
        [[maybe_unused]] const std::string& new_ae,
        [[maybe_unused]] const std::string& new_host,
        [[maybe_unused]] int new_port)
    {
    }

    virtual void notifyDestinationStatus(
        [[maybe_unused]] bool isDown, [[maybe_unused]] const std::string& routeUid, [[maybe_unused]] somi::net::Address address)
    {
    }
};

class SomiIPCMessenger : public somi::parallel::worker,
                         public somi::parallel::waiting,
                         public SomiLogger,
                         public SomiIPCMessengerInterface
{
public:
    SomiIPCMessenger();

    ~SomiIPCMessenger() override;

    SomiIPCMessenger(const SomiIPCMessenger&) = delete;
    SomiIPCMessenger(SomiIPCMessenger&&) = delete;
    SomiIPCMessenger& operator=(const SomiIPCMessenger&) = delete;

    void setTcpPort(int tcpPort);
#ifndef _MSC_VER
    void setUnixPath(std::string unixPath);
#endif

    void sendMessage(const SomiIPCEvent& e);

    void addMessage(std::unique_ptr<SomiIPCEvent> e);

    ipcRequestResultStatus requestStringFromHL7Source(const std::string& storageName,
        const std::string& studyUid,
        const std::string& reqname,
        int idx,
        unsigned int timeout,
        std::string& result,
        const somi::data::object* mo = nullptr,
        std::string* refuid = nullptr,
        unsigned int* delay_time = nullptr) override;

    // notifications
    void notifyNewStudy(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& storage,
        const somi::data::object* mo = nullptr) override;

    void notifyDuplicateStudy(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& storage,
        const somi::data::object* mo = nullptr) override;

    void notifyNewSR(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& instanceUid,
        const std::string& storage,
        const somi::data::object* mo = nullptr) override;

    void notifyCompleteStudy(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& storage,
        unsigned long num_images,
        const somi::data::object* mo = nullptr) override;

    void notifyStudySent(const std::string& studyUid,
        const std::string& storage,
        const std::string& remoteUid,
        const std::string& logUid) override;

    void notifyStudyRouted(const std::string& studyUid,
        const std::string& storage,
        const std::string& routeUid,
        unsigned int transfer_status) override;

    void notifyCStoreSCP([[maybe_unused]] const somi::net::DicomSession& session,
        [[maybe_unused]] const std::string& storage,
        [[maybe_unused]] const std::string& sop_class_uid,
        [[maybe_unused]] const std::string& sop_instance_uid) override
    {
    }

    void notifyCEchoSCP(
        [[maybe_unused]] const somi::net::DicomSession& session, [[maybe_unused]] const std::string& storage) override
    {
    }

    void notifyCFindSCP(
        [[maybe_unused]] const somi::net::DicomSession& session, [[maybe_unused]] const std::string& storage) override
    {
    }

    void notifyCMoveSCP(
        [[maybe_unused]] const somi::net::DicomSession& session, [[maybe_unused]] const std::string& storage) override
    {
    }

    void notifyNewHL7(const somi::net::HL7Session& session,
        const std::string& storage,
        const std::string& mcid,
        const std::string& hl7_message) override;

    void notifyNewORU(const somi::net::HL7Session& session,
        const std::string& storage,
        const std::string& mcid,
        const std::string& hl7_file_name) override;

    void notifyCustomEvent(const somi::net::DicomSession& session,
        const std::string& recipient,
        const std::string& eventName,
        const std::string& studyUid,
        const std::string& storage,
        const somi::data::object* mo = nullptr) override;

    void notifyCustomEvent(const std::string& event_name,
        const std::string& event_uid,
        const std::string& inreplyto_uid,
        const std::string& event_body,
        const std::string& sender,
        const std::string& recipient,
        unsigned int event_timeout,
        std::string event_flags,
        std::unordered_map<std::string, std::string> data,
        const std::string& mo_name,
        const somi::data::object* mo) override;

    void notifySwitchRouteChannel(const std::string& routeUid,
        int channel,
        const std::string& prev_ae,
        const std::string& prev_host,
        int prev_port,
        const std::string& new_ae,
        const std::string& new_host,
        int new_port) override;

    void notifyDestinationStatus(bool isDown, const std::string& routeUid, somi::net::Address address) override;

    void cancel() override
    {
        somi::parallel::worker::cancel();
        wakeup();
    }

protected:
    //    const OFMap<std::string, SomiIPCRequestResult>::iterator findRequestByEventUid(const std::string& msg_uid);
    //    bool checkIfStudyDataRequestsFinished(const std::string& storageName, const std::string& studyUid) const;

    void processIncomingMessages();

private:
    // блокировка совместного использования m_messages
    std::mutex m_semMutex;
    std::unique_ptr<SomiIPCClient> m_client;
    std::unique_ptr<SomiIPCMessageSender> m_sender;
    std::unique_ptr<SomiIPCMessageReceiver> m_receiver;
    std::list<std::unique_ptr<SomiIPCEvent>> m_messages;

    void run() override final;
};

#endif
