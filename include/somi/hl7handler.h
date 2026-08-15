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

#ifndef NSSOMI_HL7_REQUEST_HANDLER_H
#define NSSOMI_HL7_REQUEST_HANDLER_H

#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/assoc.h>

#include <somi/parallel/worker.h>
#include <somi/logfactory.h>
#include <somi/net/session.h>
#include <somi/net/connection.h>
#include <somi/hl7/mllp.h>
#include <somi/hl7/message.h>

#include <somi/properties/hl7aclentry.h>
#include <somi/properties/hl7serviceentry.h>
#include <somi/properties/hl7remoteentry.h>

#include <functional>

class DcmTransportConnection;

namespace somi
{

namespace hl7
{

// request handler parameters
class RequestHandlerWorkerParams
{
public:
    RequestHandlerWorkerParams(const somi::net::HL7Session& session, std::unique_ptr<somi::net::Connection> con)
    : m_con(std::move(con))
    , m_session(session)
    {
    }

    ~RequestHandlerWorkerParams()
    {
    }

protected:
    friend class RequestHandler;

    std::unique_ptr<somi::net::Connection> m_con;
    somi::net::HL7Session m_session;
};

class RequestHandlerWorker : public somi::parallel::worker, public SomiLogger
{
public:
    RequestHandlerWorker(uint64_t worker_id);

    ~RequestHandlerWorker() override;

    OFCondition open(const somi::net::HL7Session& session, std::unique_ptr<somi::net::Connection> con);

    bool receiveAndProcessIncomingMessage(somi::net::Connection& con,
        const somi::hl7::net::MLLP& mllp,
        const std::string& processingID,
        const std::string& appID,
        const std::string& facilityID,
        const std::string& preferredProtocolVersion,
        std::function<OFCondition(const std::string&, const somi::net::HL7Session&, const somi::hl7::Message&)> writer);

protected:
    somi::net::HL7Session m_session;
    std::unique_ptr<somi::net::Connection> m_con;
    unsigned int m_timeout;

private:
    // calling device settings
    bool m_calling_ae_known;
    somi::net::Address m_hl7RemoteAddress;
    unsigned int m_hl7RemoteIndex;
    bool m_hl7RemoteEnabled;
    enum_somiLogLevel m_hl7RemoteLogLevel;
    unsigned int m_hl7RemoteTimeout;
    std::string m_hl7RemotePreferredProtocol;

    void capture_hl7RemoteFields(unsigned int index, const somi::props::Hl7RemoteEntry& entry);

    // called service settings
    bool m_called_ae_known;
    unsigned int m_hl7servIndex;
    bool m_hl7servEnabled;
    enum_somiLogLevel m_hl7servLogLevel;
    unsigned int m_hl7servTimeout;
    std::string m_hl7servStorageName;
    std::string m_hl7servPreferredProtocol;
    std::string m_hl7servProcessingId;
    std::string m_hl7servApplication;
    std::string m_hl7servFacility;

    void capture_hl7ServiceFields(unsigned int index, const somi::props::Hl7ServiceEntry& entry);

    // acl settings
    bool m_acl_known;
    unsigned int m_hlcIndex;
    somi::props::Hl7ACLEntry::AccessMode m_hlcAccessMode;

    void capture_hlcFields(unsigned int index, const somi::props::Hl7ACLEntry& entry);

    OFCondition sendACK(somi::net::Connection& con,
        const somi::hl7::net::MLLP& mllp,
        bool appPhase,
        const std::unique_ptr<somi::hl7::Message>& pmsg,
        std::unique_ptr<somi::hl7::Message> ackMsg,
        const std::string& ackCode,
        const std::string& ackCodeReason,
        const std::string& origTriggerEvent,
        const std::string& origMessageControlID,
        const std::string& processingID,
        const std::string& sendApplication,
        const std::string& sendFacility,
        const std::string& recvApplication,
        const std::string& recvFacility,
        const std::string& preferredProtocolVersion);

    void run() override final;
};

class RequestHandler : public somi::parallel::activemanager, public SomiLogger
{
public:
    RequestHandler(unsigned int max_workers, unsigned int max_connections);

    ~RequestHandler() override;

    bool processRequest(std::unique_ptr<RequestHandlerWorkerParams> params);

private:
    std::list<std::unique_ptr<RequestHandlerWorkerParams>> m_incomings;

    size_t m_limit;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t) override final;
};

}
}
#endif  // NSSOMI_HL7_REQUEST_HANDLER_H