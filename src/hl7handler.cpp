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
#include <dcmtk/ofstd/ofcond.h>
#include <somi/globals.h>
#include <somi/hl7acl.h>
#include <somi/hl7.h>
#include <somi/hl7handler.h>
#include <somi/hl7service.h>
#include <somi/hl7remote.h>
#include <somi/hl7/definition.h>
#include <somi/hl7/ack.h>
#include <somi/hl7/mllp.h>
#include <somi/hl7/utils.h>
#include <somi/storages.h>
#include <somi/logaccess.h>
#include <somi/logger/utils.h>
#include <somi/net/utils.h>
#include <somi/utils/utils.h>
#include <somi/utils/strutil.h>
#include <somi/data/sequence.h>
#include <somi/automan.h>
#include <somi/net/error.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmnet/cond.h>
#include <inttypes.h>
#include <somi/global_logfactory.h>
#include <somi/hl7/message.h>
#include <somi/hl7/path.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/properties/hl7aclentry.h>
#include <somi/properties/hl7remoteentry.h>
#include <somi/properties/hl7serviceentry.h>
#include <somi/properties/index.h>
#include <somi/net/statistic.h>
#include <somi/storagebase.h>
#include <somi/worker.h>
#include <functional>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#ifndef HAVE_WINDOWS_H
#include <time.h>
#endif

#ifdef _MSC_VER
#include <ws2tcpip.h>
#endif

namespace somi
{

namespace hl7
{

RequestHandlerWorker::RequestHandlerWorker(uint64_t worker_id)
: somi::parallel::worker(worker_id)
, SomiLogger(getLogStorageFactory(), SOMI_HL7COMMANDHANDLER_LOG)
{
    m_timeout = 30;

    // calling device settings
    m_calling_ae_known = false;
    m_hl7RemoteIndex = 0;
    m_hl7RemoteEnabled = false;
    m_hl7RemoteLogLevel = DELL_default;
    m_hl7RemoteTimeout = 0;

    // called service settings
    m_called_ae_known = false;
    m_hl7servEnabled = false;
    m_hl7servIndex = 0;
    m_hl7servLogLevel = DELL_default;
    m_hl7servTimeout = 0;


    // acl settings
    m_acl_known = false;
    m_hlcIndex = 0;
    m_hlcAccessMode = somi::props::Hl7ACLEntry::AccessMode::kNoAccess;
}

RequestHandlerWorker::~RequestHandlerWorker(void)
{
}

void RequestHandlerWorker::capture_hl7RemoteFields(unsigned long index, const somi::props::Hl7RemoteEntry& entry)
{
    m_calling_ae_known = true;
    m_hl7RemoteIndex = index;
    m_hl7RemoteAddress = entry.address;
    m_hl7RemoteEnabled = entry.enabled;
    m_hl7RemoteLogLevel = SomiHL7RemoteManager::logLevel(entry.logLevel);
    m_hl7RemoteTimeout = entry.timeout;
    m_hl7RemotePreferredProtocol = entry.preferredProtocol;
}

void RequestHandlerWorker::capture_hl7ServiceFields(unsigned long index, const somi::props::Hl7ServiceEntry& entry)
{
    m_called_ae_known = true;
    m_hl7servIndex = index;
    m_hl7servEnabled = entry.enabled;
    m_hl7servStorageName = entry.storageName;
    m_hl7servLogLevel = SomiHl7ServiceManager::logLevel(entry.logLevel);
    m_hl7servTimeout = entry.timeout;
    m_hl7servPreferredProtocol = entry.preferredProtocol;
    m_hl7servProcessingId = somi::props::Hl7ServiceEntry::ProcessingId_to_string_view(entry.processingId);
    m_hl7servApplication = entry.application;
    m_hl7servFacility = entry.facility;
}

void RequestHandlerWorker::capture_hlcFields(unsigned long index, const somi::props::Hl7ACLEntry& entry)
{
    m_acl_known = true;
    m_hlcIndex = index;
    m_hlcAccessMode = entry.accessMode;
}

void RequestHandlerWorker::run()
{
    std::string temp_str;
    std::string accessMessage;
    bool requestProcessed = false;

    // TODO: прочитать из настроек m_hl7RemotePreferredProtocol && m_hl7servPreferredProtocol
    std::string strHL7PreferredProtocol = "2.8";
    std::string strApplication = m_hl7servApplication;
    std::string strFacility = m_hl7servFacility;
    std::string strProcessingID = m_hl7servProcessingId;

    uint64_t bytesReceived = 0, bytesSent = 0;
    unsigned int messagesReceived = 0;

    // таймер начала/конца процесса обработки
    SomiStartStopWatch(DELL_debug,
        somi::strutil::format(temp_str,
            256,
            "HL7 request handler %s -> %s",
            m_session.callingAddress().toString().c_str(),
            m_session.calledAddress().toString().c_str()));

    somi::net::StatisticStopWatch localStatUpdater, remoteStatUpdater, globalStatUpdater;

    globalStatUpdater.start(getHL7());

    // копируем адрес вызывающего
    somi::net::Address callingAddressAnyPort = m_session.callingAddress();
    // в данном случае нас не интересует его удалённый порт
    callingAddressAnyPort.port(somi::net::Port::Type::any);
    // опциональный адрес на случай разрешения IP в имя хоста
    std::optional<somi::net::Address> callingHostAddrAnyPort;

    if (!getHL7()->getHL7RemoteManager()->findEntry(callingAddressAnyPort,
            [this](const auto& index, const auto& entry)
            {
                capture_hl7RemoteFields(index, entry);
            }))
    {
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
            if (getHL7()->getHL7RemoteManager()->findEntry(*callingHostAddrAnyPort,
                    [this](const auto& index, const auto& entry)
                    {
                        capture_hl7RemoteFields(index, entry);
                    }))
            {
                _somiVLOG_DEBUG("got remote device record by host name %s (%s)",
                    callingHostAddrAnyPort->host().toString().c_str(),
                    m_session.callingHost().c_str());
            }
        }
    }

    if (!m_calling_ae_known)
    {
        m_hl7RemoteAddress = m_session.callingAddress();
        m_hl7RemoteEnabled = true;
    }
    else
    {
        remoteStatUpdater.start(m_hl7RemoteIndex, getHL7()->getHL7RemoteManager());

        m_timeout = getHL7()->getTimeout(m_hl7RemoteTimeout);
    }

    if (getHL7()->getHL7ServiceManager()->findEntry(m_session.calledAddress(),
            [this](const auto& index, const auto& entry)
            {
                capture_hl7ServiceFields(index, entry);
            }))
    {
        localStatUpdater.start(m_hl7servIndex, getHL7()->getHL7ServiceManager());

        unsigned int timeout = getHL7()->getTimeout(m_hl7servTimeout);

        m_timeout = timeout > m_timeout ? timeout : m_timeout;
    }
    else
    {
        _somiVLOG_DEBUG("No record for called HL7 service %s", m_session.calledAddress().toString().c_str());
    }

    if (m_con.get() == nullptr)
    {
        goto cleanup;
    }

    if (!getHL7()->getHL7ACLManager()->findEntry(callingAddressAnyPort,
            m_calling_ae_known,
            m_session.calledAddress(),
            m_called_ae_known,
            [this](const auto& index, const auto& entry)
            {
                if (entry.enabled)
                    capture_hlcFields(index, entry);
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
            if (getHL7()->getHL7ACLManager()->findEntry(*callingHostAddrAnyPort,
                    m_calling_ae_known,
                    m_session.calledAddress(),
                    m_called_ae_known,
                    [this](const auto& index, const auto& entry)
                    {
                        if (entry.enabled)
                            capture_hlcFields(index, entry);
                    }))
            {
                _somiVLOG_DEBUG("got acl record by host name %s (%s)",
                    callingHostAddrAnyPort->host().toString().c_str(),
                    m_session.callingHost().c_str());
            }
        }
    }

    if (m_calling_ae_known)
    {
        if (m_hl7RemoteLogLevel > getLogFilter())
        {
            setLogFilter(m_hl7RemoteLogLevel);
        }
    }

    if (m_called_ae_known)
    {
        if (m_hl7servLogLevel > getLogFilter())
        {
            setLogFilter(m_hl7servLogLevel);
        }
    }

    _somiVLOG_INFO("Association Received, called port: %d, calling host: %s (%s)",
        m_session.calledPort(),
        m_session.callingHost().c_str(),
        m_session.callingHost().c_str());

    if (!m_called_ae_known || !m_hl7servEnabled || !m_acl_known
        || m_hlcAccessMode == somi::props::Hl7ACLEntry::AccessMode::kNoAccess)
    {
        _somiVLOG_WARN("Association Rejected: Unknown/Disabled Local HL7 Service '%s' or no ACL record for remote device '%s'",
            m_session.calledAddress().toString().c_str(),
            m_session.callingAddress().toString().c_str());

        if (!m_called_ae_known)
        {
            accessMessage = "Unknown Local Service";
        }
        else if (!m_hl7servEnabled)
        {
            accessMessage = "Local Service disabled";
        }
        else if (!m_acl_known)
        {
            accessMessage = "no ACL record";
        }
        else if (m_hlcAccessMode == somi::props::Hl7ACLEntry::AccessMode::kNoAccess)
        {
            accessMessage = "Access denied";
        }
        else
        {
            accessMessage = "Unknown error";
        }

        goto cleanup;
    }

    {
        requestProcessed = true;

        _somiVLOG_DEBUG("Network timeout = %u", m_timeout);

        // прописываем соединению функцию проверки возможности ожидания
        m_con->onContinue(
            [this]([[maybe_unused]] const somi::net::Connection& con, [[maybe_unused]] unsigned long waittime) -> bool
            {
                return !cancelled();
            });

        somi::hl7::net::MLLP mllp;

        while (!cancelled())
        {
            // принимаем и обрабатываем сообщения или выходим из цикла если возникла проблема
            if (receiveAndProcessIncomingMessage(*m_con,
                    mllp,
                    strProcessingID,
                    strApplication,
                    strFacility,
                    strHL7PreferredProtocol,
                    [this](const std::string& msg_uid,
                        [[maybe_unused]] const somi::net::HL7Session& session,
                        const somi::hl7::Message& msg) -> OFCondition
                    {
                        OFCondition cond = EC_Normal;

                        auto storage = getStorageManager()->getStorageByName(m_hl7servStorageName);
                        if (storage)
                        {
                            // check if storage is ready to receive data
                            if (!storage->canStore())
                            {
                                std::string s
                                    = "Message Rejected: storage " + m_hl7servStorageName + " is not ready to receive data";
                                cond = makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, s.c_str());
                            }
                            else
                            {
                                cond = storage->addHL7Message(msg_uid, m_session, msg);
                            }
                        }
                        else
                        {
                            std::string s = "RequestHandlerWorker: Cannot open storage: ";
                            s += m_hl7servStorageName;
                            cond = makeDcmnetCondition(DIMSEC_OUTOFRESOURCES, OF_error, s.c_str());
                        }
                        return cond;
                    }))
            {
                messagesReceived++;
            }
            else
                break;
        }

        // это нужно сделать так как вышепрописанная функция имеет ограниченную область жизни
        m_con->onContinue(nullptr);
    }

    m_con->getPeerStatistics(&bytesReceived, &bytesSent);
    _somiVLOG_DEBUG("Network Statistics - received: %" PRIu64 " bytes, sent: %" PRIu64 " bytes", bytesReceived, bytesSent);

cleanup:
    getHL7()->update_hl7MessagesReceived(messagesReceived);

    globalStatUpdater.update(bytesReceived, bytesSent, bytesSent);
    globalStatUpdater.stop();

    if (m_called_ae_known)
    {
        localStatUpdater.update(bytesReceived, bytesSent, bytesSent);
        localStatUpdater.stop();

        getHL7()->getHL7ServiceManager()->updateHL7Received(
            m_hl7servIndex, requestProcessed, messagesReceived, messagesReceived, 0);
    }

    if (m_calling_ae_known)
    {
        remoteStatUpdater.update(bytesReceived, bytesSent, bytesSent);
        remoteStatUpdater.stop();

        getHL7()->getHL7RemoteManager()->updateHL7Received(
            m_hl7servIndex, requestProcessed, messagesReceived, messagesReceived, 0);
    }

    if (requestProcessed)
    {
        getAccessLogger()->OnHL7Access(m_session, true, 0, accessMessage.c_str());
    }
    else
    {
        getAccessLogger()->OnHL7Access(m_session, false, 0, accessMessage.c_str());
    }
}

// функция помошник для посылки ответа клиенту в виде ACK сообщения
OFCondition RequestHandlerWorker::sendACK(somi::net::Connection& con,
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
    const std::string& preferredProtocolVersion)
{
    std::string ackMsgID;

    // ACK сообщение еще не создано ?
    if (ackMsg.get() == nullptr)
    {
        std::unique_ptr<somi::hl7::Definition> pdef;
        if (pmsg.get() != nullptr)
        {
            pdef = std::make_unique<somi::hl7::Definition>(*pmsg);
        }
        else
        {
            pdef = std::make_unique<somi::hl7::Definition>(preferredProtocolVersion, processingID);
        }
        if (pdef.get() == nullptr)
            return EC_MemoryExhausted;

        ackMsgID = somi::hl7::Utils::makeMessageControlID(
            static_cast<uint64_t>(somi::data::getSequences()->getValue("DHL7SEQ", true)));
        ackMsg = pdef->newMessage(ackMsgID);
        if (ackMsg.get() == nullptr)
            return EC_MemoryExhausted;

        pdef->sendingApp(*ackMsg, sendApplication);
        pdef->sendingFacility(*ackMsg, sendFacility);
        pdef->receivingApp(*ackMsg, recvApplication);
        pdef->receivingFacility(*ackMsg, recvFacility);

        somi::hl7::ACK(origTriggerEvent, origMessageControlID, ackCode, ackCodeReason).toMessage(*pdef, *ackMsg);
    }
    else
    {
        // ACK сообщение предоставлено клентом
        ackMsgID = ackMsg->toString(Path(1, "MSH", 10, 1, 1));
        if (ackMsgID.empty())
        {
            // если клиент не указал Message Control ID формируем его
            somi::hl7::Definition def(*ackMsg);
            ackMsgID = somi::hl7::Utils::makeMessageControlID(
                static_cast<uint64_t>(somi::data::getSequences()->getValue("DHL7SEQ", true)));
            def.messageControlID(*ackMsg, ackMsgID);
        }
    }

    OFCondition cond;

    // запрашиваем обработку события у системы автоматизации
    if (appPhase)
    {
        cond = getAutomationManager()->eventInHL7ApplicationAcknowledgment(
            m_session.callingAddress(), m_session.calledAddress(), pmsg.get(), ackMsg, this);
    }
    else
    {
        cond = getAutomationManager()->eventInHL7AcceptAcknowledgment(
            m_session.callingAddress(), m_session.calledAddress(), pmsg.get(), ackMsg, this);
    }

    if (cond.good())
    {
        _somiVLOG_WARN("%s acknowledgment message was processed by automation scenarious", ackMsgID.c_str());
    }
    else
    {
        // фиксируем ошибку но будем пытаться продолжать ответ
        _somiVLOG_ERR("Automation scenarious for acknowledgment message %s failed: %s", ackMsgID.c_str(), cond.text());
    }

    if (ackMsg.get() == nullptr)
    {
        // сценарий ничего не вернул
        _somiVLOG_ERR("%s acknowledgment message was removed by automation scenarious", ackMsgID.c_str());
        return EC_IllegalCall;
    }

    return mllp.send(con,
        *ackMsg,
        ackMsg->config(),
        [this, appPhase](std::string_view data)
        {
            _somiLOG_DEBUG(memory2dump("Outgoing ACK data: ", data.data(), data.length(), 0, 24));

            if (infoLevelVerbosity())
            {
                std::string msg_view;
                msg_view.reserve(data.size() + 32);
                msg_view = appPhase ? "Send Application Acknowledgment:\n" : "Send Accept Acknowledgment:\n";
                msg_view += data;
                _somiLOG_INFO(msg_view);
            }
        });
}

bool RequestHandlerWorker::receiveAndProcessIncomingMessage(somi::net::Connection& con,
    const somi::hl7::net::MLLP& mllp,
    const std::string& processingID,
    const std::string& appID,
    const std::string& facilityID,
    const std::string& preferredProtocolVersion,
    std::function<OFCondition(const std::string&, const somi::net::HL7Session&, const somi::hl7::Message&)> writer)
{
    std::string strApplication = appID;
    std::string strFacility = facilityID;

    std::unique_ptr<somi::hl7::Message> pmsg;

    // читаем входящее HL7 сообщение
    OFCondition cond = mllp.recv(con,
        pmsg,
        [this](bool valid_data, std::string_view data)
        {
            if (valid_data)
            {
                _somiLOG_DEBUG(memory2dump("Valid message data: ", data.data(), data.length(), 0, 24));

                if (infoLevelVerbosity())
                {
                    // для удобства поддержки выводим в виде текста а не дампа
                    std::string msg_view;
                    msg_view.reserve(data.size() + 32);
                    msg_view = "Valid message:\n";
                    // это необходимо чтобы избежать возможности разрыва сообщения при выводе
                    msg_view += data;
                    _somiLOG_INFO(msg_view);
                }
            }
            else
            {
                _somiLOG_INFO(memory2dump("INVALID message raw data: ", data.data(), data.length(), 0, 24));
            }
        });

    if (cond.bad())
    {
        // возникла проблема в процессе приёма сообщения
        // это нормально если соединение было закрыто клиентом без посылки данных
        if (cond != EC_SOMI_NET_ConnectionClosed)
        {
            _somiVLOG_WARN("Failed to receive HL7 message: %s", cond.text());
        }
        // возвращаем флаг неудачи
        return false;
    }

    // новое сообщение получено
    std::string origMessageControlID = pmsg->toString(Path(1, "MSH", 10, 1, 1));
    std::string origMessageSendingApplication = pmsg->toString(Path(1, "MSH", 3, 1, 1));
    std::string origMessageSendingFacility = pmsg->toString(Path(1, "MSH", 4, 1, 1));
    std::string origTriggerEvent = pmsg->toString(Path(1, "MSH", 9, 1, 2));

    _somiVLOG_INFO("Message \"%s\", \"%s\" was received from application \"%s\" facility \"%s\"",
        origTriggerEvent.c_str(),
        origMessageControlID.c_str(),
        origMessageSendingApplication.c_str(),
        origMessageSendingFacility.c_str());

    std::string ackCode;
    std::string ackCodeReason;
    std::unique_ptr<somi::hl7::Message> ackMsg;
    // событие Message Accept обработано правилом пользователя?
    bool ack_automation = false;

    // фаза обработки принятого но еще не сохранённого сообщения
    {
        // запрашиваем обработку события у системы автоматизации
        cond = getAutomationManager()->eventInHL7AcceptMessage(
            m_session.callingAddress(), m_session.calledAddress(), pmsg, ackCode, ackCodeReason, ackMsg, this);

        if (cond.good())
        {
            if (ackCode.empty())
            {
                // код не указан, пробуем получить его из ACK сообщения если клиент его сформировал
                if (ackMsg != nullptr)
                {
                    ackCode = ackMsg->toString(Path(1, "MSA", 1));
                }
                // если ничего не нашлось то код считаем = CA
                if (ackCode.empty())
                    ackCode = "CA";
            }
            // ставим флаг факта запуска сценария на HL7 Message Accept
            ack_automation = true;

            _somiVLOG_WARN("Message %s:%s acceptance was acknowledged by automation scenarious, code=%s, reason=%s",
                origMessageSendingApplication.c_str(),
                origMessageControlID.c_str(),
                ackCode.c_str(),
                ackCodeReason.c_str());

            if (pmsg.get() != nullptr)
            {
                if (debugLevelVerbosity())
                {
                    std::string msg_view;
                    msg_view.reserve(pmsg->size() + 32);
                    msg_view = "Acknowledged message:\n";
                    msg_view += pmsg->toString();
                    _somiLOG_DEBUG(msg_view);
                }
            }
        }
        else
        {
            // правила пользователя нет, действуем по встроенному сценарию обработки
            // забираем входящее сообщение как есть

            // предварительно ставим статус Commit Accept
            ackCode = "CA";
        }
    }
    // используется расширенный режим уведомления о полученном сообщении ?
    bool acknowledgmentEnhancedMode = false;
    // тип уведомления которое отправляем клиенту для подтверждение приёма (расширенный режим)
    std::string strAcceptAcknowledgmentType = "";
    // тип уведомления которое отправляем клиенту для подтверждение обработки (расширенный режим)
    std::string strApplicationAcknowledgmentType = "";

    // если сообщение всё еще доступно
    if (pmsg.get() != nullptr)
    {
        // читаем требуемые настройки протокола ответа ACK из входящего сообщения
        const somi::hl7::Message& msg = *(pmsg.get());
        somi::hl7::Definition def(msg);

        strAcceptAcknowledgmentType = def.acceptAcknowledgmentType(msg);
        strApplicationAcknowledgmentType = def.applicationAcknowledgmentType(msg);
        acknowledgmentEnhancedMode = !(strAcceptAcknowledgmentType.empty() && strApplicationAcknowledgmentType.empty());

        origMessageControlID = def.messageControlID(msg);
        origTriggerEvent = std::get<1>(def.messageType(msg));

        // отвечаем клиенту от имени приложения и facility которые он вызвал
        // эту логику возможно стоит сделать конфигурируемой
        strApplication = def.receivingApp(msg);
        strFacility = def.receivingFacility(msg);
        origMessageSendingApplication = def.sendingApp(msg);
        origMessageSendingFacility = def.sendingFacility(msg);
    }

    // если сообщение уже недоступно
    if (pmsg.get() == nullptr)
    {
        // входящее сообщение исчезло, например стерто в сценарии автоматизации
        // формируем код ошибки чтобы уведомить клиента

        if (ackCode == "CA" || ackCode == "AA")
        {
            // статус пока что положительный, нужно его сменить
            if (ack_automation)
            {
                // обнаружен запуск сценариев автоматизации
                // считаем это за Commit Reject
                ackCode = acknowledgmentEnhancedMode ? "CR" : "AR";
                // текстовое описание ACK кода должен подготовить сценарий
            }
            else
            {
                // такого быть не должно, ошибка
                ackCode = acknowledgmentEnhancedMode ? "CE" : "AE";
                ackCodeReason = "Empty message";
            }
        }
    }

    if ((acknowledgmentEnhancedMode && ackCode != "CA") || (!acknowledgmentEnhancedMode && ackCode != "AA"))
    {
        // возник отказ в приёме сообщения еще до попытки сохранения в хранилище

        // есть необходимость в отправке ACK ?
        if (!acknowledgmentEnhancedMode || strAcceptAcknowledgmentType == "AL" || strAcceptAcknowledgmentType == "ER")
        {
            cond = sendACK(con,
                mllp,
                false,
                pmsg,
                std::move(ackMsg),
                ackCode,
                ackCodeReason,
                origTriggerEvent,
                origMessageControlID,
                processingID,
                strApplication,
                strFacility,
                origMessageSendingApplication,
                origMessageSendingFacility,
                preferredProtocolVersion);
            if (cond.bad())
            {
                _somiVLOG_ERR("Failed to send Accept Acknowledgment message: %s", cond.text());
                // не смогли отправить NACK
                // возвращаем флаг неудачи
                return false;
            }
        }
        // все хорошо можно принимать следующее
        return true;
    }

    // формируем UID для регистрации сообщения в хранилизе
    // пока формируем новый для каждого сообщения так как нам не важно есть ли дубликаты
    std::string msg_uid = createGUID();

    // время сохранить сообщение в хранилище
    {
        if (writer)
        {
            cond = writer(msg_uid, m_session, *pmsg);
        }
        else
            cond = EC_Normal;

        if (cond.good())
        {
            // отлично, сообщение сохранено
            _somiVLOG_INFO("HL7 message \"%s\" \"%s\" added to storage \"%s\": %s",
                msg_uid.c_str(),
                origMessageControlID.c_str(),
                m_hl7servStorageName.c_str(),
                cond.text());

            // есть необходимость в отправке успешного ACK клиенту ?
            if (!acknowledgmentEnhancedMode || strAcceptAcknowledgmentType == "AL" || strAcceptAcknowledgmentType == "SU")
            {
                ackCode = acknowledgmentEnhancedMode ? "CA" : "AA";
                ackCodeReason.clear();

                cond = sendACK(con,
                    mllp,
                    false,
                    pmsg,
                    std::move(ackMsg),
                    ackCode,
                    ackCodeReason,
                    origTriggerEvent,
                    origMessageControlID,
                    processingID,
                    strApplication,
                    strFacility,
                    origMessageSendingApplication,
                    origMessageSendingFacility,
                    preferredProtocolVersion);
                if (cond.bad())
                {
                    _somiVLOG_ERR("Failed to send Accept Acknowledgment message: %s", cond.text());
                    // не смогли отправить ACK
                    // возвращаем флаг неудачи
                    return false;
                }
            }
        }
        else
        {
            _somiVLOG_ERR("Failed to add HL7 message \"%s\" to storage \"%s\": %s",
                origMessageControlID.c_str(),
                m_hl7servStorageName.c_str(),
                cond.text());

            // пришёл отказ от хранилища
            ackCode = acknowledgmentEnhancedMode ? "CR" : "AR";
            ackCodeReason = "Failed to register HL7 message in storage";

            // есть необходимость в отправке ACK ?
            if (!acknowledgmentEnhancedMode || strAcceptAcknowledgmentType == "AL"
                || (ackCode == "CA" && strAcceptAcknowledgmentType == "SU")
                || (ackCode != "CA" && strAcceptAcknowledgmentType == "ER"))
            {
                cond = sendACK(con,
                    mllp,
                    false,
                    pmsg,
                    std::move(ackMsg),
                    ackCode,
                    ackCodeReason,
                    origTriggerEvent,
                    origMessageControlID,
                    processingID,
                    strApplication,
                    strFacility,
                    origMessageSendingApplication,
                    origMessageSendingFacility,
                    preferredProtocolVersion);
                if (cond.bad())
                {
                    _somiVLOG_ERR("Failed to send Accept Acknowledgment message: %s", cond.text());
                    // не смогли отправить NACK
                    // возвращаем флаг неудачи
                    return false;
                }
            }
            // можно продолжать
            return true;
        }
    }

    // фаза обработки сообщения логикой приложения/автоматизации
    // внимание, мы отдаём сообщение обработчику и обратно его не забираем
    // на этом этапе изменение принятого и сохраненного сообщения невозможно
    {
        // стираем предыдущий ответ если он был
        ackMsg.reset();

        cond = getAutomationManager()->eventInHL7ProcessMessage(
            m_session.callingAddress(), m_session.calledAddress(), *pmsg, ackCode, ackCodeReason, ackMsg, this);
        if (cond.good())
        {
            if (ackCode.empty())
            {
                // код не указан, пробуем получить его из ACK сообщения если клиент его сформировал
                if (ackMsg != nullptr)
                {
                    ackCode = ackMsg->toString(Path(1, "MSA", 1));
                }
                // если ничего не нашлось то код считаем = AA
                if (ackCode.empty())
                    ackCode = "AA";
            }

            _somiVLOG_WARN("Message %s:%s application processing was acknowledged by automation scenarious, code=%s, reason=%s",
                origMessageSendingApplication.c_str(),
                origMessageControlID.c_str(),
                ackCode.c_str(),
                ackCodeReason.c_str());
        }
        else
        {
            // правила пользователя нет, действуем по встроенному сценарию обработки
            // забираем входящее сообщение как есть

            // предварительно ставим статус Application Accept
            ackCode = "AA";
            ackCodeReason.clear();
        }

        // мы можем отправлять ACK о статуса обработки сообщения приложением только в расширенном режиме
        if (acknowledgmentEnhancedMode)
        {
            // есть необходимость в отправке ACK ?
            if (strApplicationAcknowledgmentType == "AL" || (ackCode == "AA" && strApplicationAcknowledgmentType == "SU")
                || (ackCode != "AA" && strApplicationAcknowledgmentType == "ER"))
            {
                cond = sendACK(con,
                    mllp,
                    true,
                    pmsg,
                    std::move(ackMsg),
                    ackCode,
                    ackCodeReason,
                    origTriggerEvent,
                    origMessageControlID,
                    processingID,
                    strApplication,
                    strFacility,
                    origMessageSendingApplication,
                    origMessageSendingFacility,
                    preferredProtocolVersion);
                if (cond.bad())
                {
                    _somiVLOG_ERR("Failed to send Application Acknowledgment message: %s", cond.text());
                    // не смогли отправить NACK - сигнализируем
                    return false;
                }
            }
        }
    }

    // все фазы приёма и обработки завершены успешно
    return true;
}

OFCondition RequestHandlerWorker::open(const somi::net::HL7Session& session, std::unique_ptr<somi::net::Connection> con)
{
    if (con.get() == nullptr)
    {
        _somiLOG_ERR("Connection parameter is empty");
        return EC_IllegalParameter;
    }

    m_con = std::move(con);
    m_session = session;

    // устанавливаем префикс логов с точностью как возможно на данный момент
    std::string log_prefix;
    log_prefix = std::string("{") + m_session.callingHost() + ":" + std::to_string(m_session.callingPort()) + "}->" + "{"
        + i2ostr(m_session.calledPort());
    if (m_session.calledHost().length())
        log_prefix += std::string(":") + m_session.calledHost();

    log_prefix += "}";

    setLogPrefix(log_prefix);

    m_timeout = m_con->getTransferTimeout();

    return EC_Normal;
}

// HL7 TCP Service Manager
RequestHandler::RequestHandler(unsigned int max_workers, unsigned int max_connections)
: somi::parallel::activemanager(max_workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_HL7COMMANDHANDLERMANAGER_LOG)
{
    _somiLOG_WARN("Starting HL7 Request Handler Manager");

    m_limit = max_connections;
}

RequestHandler::~RequestHandler(void)
{
    size_t n = m_incomings.size();

    if (n)
    {
        _somiVLOG_WARN("Shutting down %u queued incoming HL7 connections", static_cast<unsigned int>(n));
    }

    _somiLOG_WARN("Stopping HL7 Request Handler Manager");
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
            _somiVLOG_ERR("Failed to open worker thread for incoming request - port=%d con=%p workers=%u",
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
                "Alarm! Limit for number (%d) of HL7 TCP incoming connections is exceeded!", static_cast<int>(m_limit));
            // locker.unlock();
            // dumpQueue();
            return false;
        }

        m_incomings.push_back(std::move(params));
    }

    wakeUpManager();

    return true;
}
}
}
