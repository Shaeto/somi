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

    virtual ipcRequestResultStatus requestStringFromHL7Source(const std::string& storageName,
        const std::string& studyUid,
        const std::string& reqname,
        int idx,
        int timeout,
        std::string& result,
        const somi::data::object* mo = NULL,
        std::string* refuid = NULL,
        int* delay_time = NULL)
    {
        return irs_failed;
    }

    // notifications
    virtual void notifyNewStudy(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& storage,
        const somi::data::object* mo = NULL)
    {
    }

    virtual void notifyDuplicateStudy(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& storage,
        const somi::data::object* mo = NULL)
    {
    }

    virtual void notifyNewSR(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& instanceUid,
        const std::string& storage,
        const somi::data::object* mo = NULL)
    {
    }

    virtual void notifyCompleteStudy(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& storage,
        unsigned int num_images,
        const somi::data::object* mo = NULL)
    {
    }

    virtual void notifyStudySent(
        const std::string& studyUid, const std::string& storage, const std::string& remoteUid, const std::string& logUid)
    {
    }

    virtual void notifyStudyRouted(
        const std::string& studyUid, const std::string& storage, const std::string& routeUid, int transfer_status)
    {
    }

    virtual void notifyCStoreSCP(const somi::net::DicomSession& session,
        const std::string& storage,
        const std::string& sop_class_uid,
        const std::string& sop_instance_uid)
    {
    }

    virtual void notifyCEchoSCP(const somi::net::DicomSession& session, const std::string& storage)
    {
    }

    virtual void notifyCFindSCP(const somi::net::DicomSession& session, const std::string& storage)
    {
    }

    virtual void notifyCMoveSCP(const somi::net::DicomSession& session, const std::string& storage)
    {
    }

    virtual void notifyNewHL7(const somi::net::HL7Session& session,
        const std::string& storage,
        const std::string& mcid,
        const std::string& hl7_message)
    {
    }

    virtual void notifyNewORU(const somi::net::HL7Session& session,
        const std::string& storage,
        const std::string& mcid,
        const std::string& hl7_file_name)
    {
    }

    virtual void notifyCustomEvent(const somi::net::DicomSession& session,
        const std::string& recipient,
        const std::string& eventName,
        const std::string& studyUid,
        const std::string& storage,
        const somi::data::object* mo = NULL)
    {
    }

    virtual void notifyCustomEvent(const std::string& event_name,
        const std::string& event_uid,
        const std::string& inreplyto_uid,
        const std::string& event_body,
        const std::string& sender,
        const std::string& recipient,
        unsigned int event_timeout,
        std::string event_flags,
        std::unordered_map<std::string, std::string> data,
        const std::string& mo_name,
        const somi::data::object* mo = nullptr)
    {
    }

    virtual void notifySwitchRouteChannel(const std::string& routeUid,
        int channel,
        const std::string& prev_ae,
        const std::string& prev_host,
        int prev_port,
        const std::string& new_ae,
        const std::string& new_host,
        int new_port)
    {
    }

    virtual void notifyDestinationStatus(bool isDown, const std::string& routeUid, somi::net::Address address)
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
        int timeout,
        std::string& result,
        const somi::data::object* mo = NULL,
        std::string* refuid = NULL,
        int* delay_time = NULL) override;

    // notifications
    void notifyNewStudy(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& storage,
        const somi::data::object* mo = NULL) override;

    void notifyDuplicateStudy(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& storage,
        const somi::data::object* mo = NULL) override;

    void notifyNewSR(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& instanceUid,
        const std::string& storage,
        const somi::data::object* mo = NULL) override;

    void notifyCompleteStudy(const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& storage,
        unsigned int num_images,
        const somi::data::object* mo = NULL) override;

    void notifyStudySent(const std::string& studyUid,
        const std::string& storage,
        const std::string& remoteUid,
        const std::string& logUid) override;

    void notifyStudyRouted(
        const std::string& studyUid, const std::string& storage, const std::string& routeUid, int transfer_status) override;

    void notifyCStoreSCP(const somi::net::DicomSession& session,
        const std::string& storage,
        const std::string& sop_class_uid,
        const std::string& sop_instance_uid) override
    {
    }

    void notifyCEchoSCP(const somi::net::DicomSession& session, const std::string& storage) override
    {
    }

    void notifyCFindSCP(const somi::net::DicomSession& session, const std::string& storage) override
    {
    }

    void notifyCMoveSCP(const somi::net::DicomSession& session, const std::string& storage) override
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
        const somi::data::object* mo = NULL) override;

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
