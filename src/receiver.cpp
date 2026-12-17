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

#include <somi/receiver.h>
#include <somi/globals.h>
#include <somi/localaes.h>
#include <somi/aes.h>
#include <somi/handler.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/data/sequence.h>
#include <somi/utils/utils.h>
#include <somi/net/layer.h>
#include <somi/net/sock/acceptor.h>
#include <somi/net/sock/worker.h>
#include <somi/net/ssl/connection.h>
#include <dcmtk/dcmnet/dcmlayer.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/ofstd/ofcond.h>
#include <inttypes.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/net/session.h>
#include <somi/net/tcp/connection.h>
#include <somi/properties/aelocaltable.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/index.h>
#include <chrono>
#include <functional>
#include <thread>
#include <utility>

namespace somi
{

namespace dicom
{

// класс превращения принятого ранее входящего запроса
// из дескриптора и сопутствующих мета параметров в экземпляр класса "сетевое соединение"
class SocketAcceptor final : public somi::net::SocketAcceptor, public SomiLogger
{
public:
    using somi::net::SocketAcceptor::SocketAcceptor;

protected:
    OFCondition createConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        const somi::net::Address& socket_addr,
        DcmNativeSocketType sock,
        unsigned int transferTimeout,
        std::unique_ptr<somi::net::Connection>& con) const override final
    {
        // важнейший метод: создаем экземпляр класса передачи данных по сокету и информации об адресе

        unsigned int transferTimeoutNorm = getAES()->getTimeout(transferTimeout);
        _somiVLOG_INFO("create server connection for socket [%s -> %s, %s], timeout=%u",
            calling.toString().c_str(),
            called.toString().c_str(),
            socket_addr.toString().c_str(),
            transferTimeoutNorm);

        somi::net::Address tAddress;
        std::shared_ptr<somi::net::Layer> layer;
        OFCondition cond = getAES()->getLocalAEManager()->allocTransportLayer(called, tAddress, layer);
        if (cond.bad())
        {
            _somiVLOG_INFO("DICOM service manager failed to allocate transport layer object for [%s -> %s, %s]: %s",
                calling.toString().c_str(),
                called.toString().c_str(),
                socket_addr.toString().c_str(),
                cond.text());
            return cond;
        }
        bool secureConnection = tAddress.isSecure();
        std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, secureConnection));
        if (!tcon)
        {
            _somiVLOG_INFO("Transport layer %p failed to create connection object for [%s -> %s, %s]",
                reinterpret_cast<void*>(layer.get()),
                calling.toString().c_str(),
                called.toString().c_str(),
                socket_addr.toString().c_str());
            return EC_IllegalParameter;
        }
        if (secureConnection)
        {
            con = std::make_unique<somi::net::ConnectionSSL>(tAddress.scheme(), transferTimeoutNorm, layer, std::move(tcon));
        }
        else
        {
            con = std::make_unique<somi::net::ConnectionTCP>(tAddress.scheme(), transferTimeoutNorm, layer, std::move(tcon));
        }
        if (con == nullptr)
            return EC_MemoryExhausted;

        cond = con->serverSideHandshake();
        if (cond.bad())
        {
            _somiVLOG_WARN("Transport connection %p failed to negotiate handshake for [%s -> %s, %s]: %s",
                reinterpret_cast<void*>(con.get()),
                calling.toString().c_str(),
                tAddress.toString().c_str(),
                socket_addr.toString().c_str(),
                cond.text());

            if (debugLevelVerbosity())
            {
                std::string con_info;
                _somiLOG_DEBUG(con->dumpConnectionParameters(con_info));
            }

            return cond;
        }

        if (debugLevelVerbosity())
        {
            std::string con_info;
            _somiLOG_DEBUG(con->dumpConnectionParameters(con_info));
        }

        return EC_Normal;
    }
};

// финальная реализация приёмника DICOM TCP/TLS сетевых запросов СОМИ
class SocketAcceptWorker final : public somi::net::SocketAcceptWorker, public SomiLogger
{
public:
    // наследуем конструкторы
    using somi::net::SocketAcceptWorker::SocketAcceptWorker;

protected:
    // наследуем событийные методы

    void onListenStart(
        const somi::net::Address& listen_address, const somi::net::Address& assigned_address) const override final
    {
        _somiVLOG_INFO("DICOM accept worker %" PRIu64 " [%s] start listening on [%s]",
            getWorkerID(),
            listen_address.toString().c_str(),
            assigned_address.toString().c_str());
    }

    void onListenStop(const somi::net::Address& listen_address) const override final
    {
        _somiVLOG_INFO("DICOM accept worker %" PRIu64 " [%s] stop listening", getWorkerID(), listen_address.toString().c_str());
    }

    // метод получающий готовое к использованию сетевое подключение
    // в данном случае мы передаём его дальше менеджеру
    // исполнения DICOM запросов
    void onConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        std::unique_ptr<somi::net::Connection> con) const override final
    {
        _somiVLOG_INFO("accept worker %" PRIu64 " received request %s -> %s",
            getWorkerID(),
            calling.toString().c_str(),
            called.toString().c_str());

        somi::net::Address calling_service_address = calling;
        somi::net::Address called_service_address = called;

        if (con->getTransferScheme().isAddress())
        {
            // присваиваем адресам название схемы сервиса обработки запросов
            // эти данные были получены при создании соединения в методе createConnection(...)
            calling_service_address.scheme(con->getTransferScheme());
            called_service_address.scheme(con->getTransferScheme());
        }

        somi::net::DicomSession session(static_cast<uint64_t>(somi::data::getSequences()->getValue("__CID__", true, false)) + 1,
            calling_service_address,
            called_service_address);
        session.startTime(getTimeMilliseconds());

        DEFINE_LOCAL_LOG(cid_log);
        chainLog(LOCAL_LOG(cid_log));
        LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(session.cid()));

        if (!getDicomRequestHandlerManager()->processRequest(
                std::make_unique<RequestHandlerWorkerParams>(session, std::move(con))))
        {
            _somiVLLOG_ERR(cid_log,
                "Local AE %s unable to process request from %s",
                called.toString().c_str(),
                calling.toString().c_str());
        }
    }

    // реализуем метод создания работником экземпляра класса приёма запроса
    OFCondition createNetworkAcceptor(unsigned int acceptTimeout,
        unsigned int transferTimeout,
        unsigned int backlog,
        std::unique_ptr<somi::net::Acceptor>& acceptor) const override final
    {
        std::unique_ptr<SocketAcceptor> acc = std::make_unique<SocketAcceptor>(acceptTimeout, transferTimeout, backlog);
        chainLog(*acc);
        acceptor = std::move(acc);
        return EC_Normal;
    }
};

// финальная реализация менеджера приёма сетевых DICOM TCP/TLS запросов
class SocketAcceptManager final : public somi::net::SocketAcceptManager, public SomiLogger
{
public:
    // наследуем конструкторы
    using somi::net::SocketAcceptManager::SocketAcceptManager;

private:
    OFCondition createAcceptWorker(uint64_t id,
        const somi::net::Address& address,
        unsigned int acceptTimeout,
        unsigned int transferTimeout,
        unsigned int backlog,
        std::unique_ptr<somi::worker>& accept_worker) override final
    {
        _somiVLOG_INFO("create DICOM protocol network acceptor [%" PRIu64 ", %s]", id, address.toString().c_str());
        auto worker_ = std::make_unique<SocketAcceptWorker>(id, this);
        chainLog(*worker_);
        OFCondition cond = worker_->open(address, acceptTimeout, transferTimeout, backlog);
        if (cond.bad())
        {
            _somiVLOG_ERR(
                "open DICOM protocol network acceptor [%" PRIu64 ", %s]: %s", id, address.toString().c_str(), cond.text());
            return cond;
        }
        accept_worker = std::move(worker_);
        return EC_Normal;
    }

    void onAcceptorState(const std::string& handler_uid, const SocketAcceptWorker::State& state) const override
    {
        auto index = SomiAeLocalManager::index_type(handler_uid);

        bool is_error_state = state.state == SocketAcceptWorker::acceptor_state::error;
        if (is_error_state)
        {
            somi::net::Address service_addr;
            getAES()->getLocalAEManager()->getEntry(index,
                [&service_addr]([[maybe_unused]] const auto& index_, const auto& entry_)
                {
                    service_addr = entry_.address;
                });
            _somiVLOG_ERR("Failed to start DICOM service [%s]: %s", service_addr.toString().c_str(), state.details.c_str());
        }
        getAES()->getLocalAEManager()->updateStatusMessage(index, is_error_state ? "fail" : "OK", is_error_state);
    }
};

RequestReceiver::RequestReceiver(unsigned int max_listeners)
: somi::parallel::worker(0)
, SomiLogger(getLogStorageFactory(), SOMI_DICOMSCPMANAGER_LOG)
{
    m_opened = false;
    m_max_listeners = max_listeners;
}

RequestReceiver::~RequestReceiver()
{
    close();
}

void RequestReceiver::open()
{
    if (m_opened)
        return;

    std::unique_ptr<SocketAcceptManager> acceptor = std::make_unique<SocketAcceptManager>(m_max_listeners, 500, 60, 60, 50);
    chainLog(*acceptor);
    m_acceptor = std::move(acceptor);
    m_acceptor->start();

    using namespace somi::props;

    getPropertiesManager()->persistence().get_aeLocalTable().addEventListener(TableEntity<AeLocalTable>::EventType::kAny,
        "somi::dicom::RequestReceiver",
        [this](auto event,
            const auto& index,
            const auto& entry,
            [[maybe_unused]] const auto& change_mask,
            [[maybe_unused]] const auto& entry_meta)
        {
            switch (event)
            {
                case TableEntity<AeLocalTable>::EventType::kAdd:
                case TableEntity<AeLocalTable>::EventType::kSet:
                case TableEntity<AeLocalTable>::EventType::kLoad:
                    if (entry.enabled)
                    {
                        m_acceptor->acceptorAdd(std::to_string(index), entry.address, entry.timeout);
                    }
                    else
                    {
                        m_acceptor->acceptorRemove(std::to_string(index));
                        getAES()->getLocalAEManager()->updateStatusMessage(index, "INACTIVE", false);
                    }
                    break;
                case TableEntity<AeLocalTable>::EventType::kRemove:
                    m_acceptor->acceptorRemove(std::to_string(index));
                    break;
                default:
                    break;
            }
        });

    m_opened = true;
    _somiLOG_INFO("service opened");
}

void RequestReceiver::close()
{
    if (!m_opened)
        return;

    using namespace somi::props;

    getPropertiesManager()->persistence().get_aeLocalTable().removeEventListener(
        TableEntity<AeLocalTable>::EventType::kAny, "somi::dicom::RequestReceiver");

    if (m_acceptor)
    {
        m_acceptor->cancel();
        m_acceptor->join();
        m_acceptor.reset();
    }

    m_opened = false;
    _somiLOG_INFO("service closed");
}

void RequestReceiver::workBegin()
{
    somi::parallel::worker::workBegin();
    open();
}

void RequestReceiver::run()
{
    while (!cancelled())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

void RequestReceiver::workDone()
{
    close();
    somi::parallel::worker::workBegin();
}

}
}
