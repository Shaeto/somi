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

#include <somi/wamp/library.h>
#include <somi/parallel/worker.h>
#include <somi/logfactory.h>
#include <bonefish/rawsocket/rawsocket_server.hpp>
#include <bonefish/rawsocket/uds_listener.hpp>
#include <bonefish/rawsocket/tcp_listener.hpp>
#include <bonefish/rawsocket/uds_ws_listener.hpp>
#include <bonefish/rawsocket/tcp_ws_listener.hpp>
#include <bonefish/router/wamp_routers.hpp>
#include <bonefish/serialization/wamp_serializers.hpp>
#include <bonefish/serialization/msgpack_serializer.hpp>
#include <bonefish/serialization/json_serializer.hpp>
#include <bonefish/trace/trace.hpp>
#include <boost/asio/executor_work_guard.hpp>
#include <boost/asio/impl/io_context.hpp>
#include <boost/asio/impl/io_context.ipp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/impl/address.ipp>
#include <somi/net/address.h>
#include <exception>
#include <string>

#include "bonefish/rawsocket/rawsocket_listener.hpp"
#include "bonefish/router/wamp_router.hpp"

namespace somi
{
namespace wamp
{

// global definitions
static std::unique_ptr<boost::asio::io_context> g_io_context;
static std::unique_ptr<boost::asio::executor_work_guard<boost::asio::io_context::executor_type>> g_io_work_guard;
static std::unique_ptr<somi::parallel::fworker> g_worker;
static std::shared_ptr<bonefish::wamp_routers> g_routers;

static std::shared_ptr<bonefish::rawsocket_listener> g_raw_listener;
static std::shared_ptr<bonefish::rawsocket_listener> g_ws_listener;
static std::shared_ptr<bonefish::rawsocket_server> g_server;

bool init([[maybe_unused]] const SomiLogger& logger,
    const std::weak_ptr<somi::auth::provider>& auth_provider,
    const somi::net::Address& raw_listener,
    const somi::net::Address& ws_listener,
    unsigned int max_sessions_per_router_allowed,
    const std::string& realm,
    std::string_view somi_prefix)
{
    try
    {
        g_io_context = std::make_unique<boost::asio::io_context>();

        g_routers = std::make_shared<bonefish::wamp_routers>();
        std::shared_ptr<bonefish::wamp_router> router
            = std::make_shared<bonefish::wamp_router>(*g_io_context, realm, auth_provider, max_sessions_per_router_allowed, somi_prefix);
        g_routers->add_router(router);

        std::shared_ptr<bonefish::wamp_serializers> serializers = std::make_shared<bonefish::wamp_serializers>();
        serializers->add_serializer(std::make_shared<bonefish::msgpack_serializer>());
        serializers->add_serializer(std::make_shared<bonefish::json_serializer>());

        g_server = std::make_shared<bonefish::rawsocket_server>(*g_io_context, g_routers, serializers);

        switch (raw_listener.scheme().typeof())
        {
            case somi::net::Scheme::Type::unix:
            {
                std::shared_ptr<bonefish::uds_listener> uds_listener
                    = std::make_shared<bonefish::uds_listener>(*g_io_context, raw_listener.host().toString());
                g_raw_listener = uds_listener;
                g_server->attach_listener(std::static_pointer_cast<bonefish::rawsocket_listener>(uds_listener));
            }
            break;
            case somi::net::Scheme::Type::tcp:
            {
                std::shared_ptr<bonefish::tcp_listener> tcp_listener = std::make_shared<bonefish::tcp_listener>(*g_io_context,
                    boost::asio::ip::make_address(raw_listener.host().tcp_hostname()),
                    raw_listener.port().tcp_port());
                g_raw_listener = tcp_listener;
                g_server->attach_listener(std::static_pointer_cast<bonefish::rawsocket_listener>(tcp_listener));
            }
            break;
            default:
                break;
        }

        switch (ws_listener.scheme().typeof())
        {
            case somi::net::Scheme::Type::unix:
            case somi::net::Scheme::Type::wsunix:
            {
                std::shared_ptr<bonefish::uds_ws_listener> uds_ws_listener
                    = std::make_shared<bonefish::uds_ws_listener>(*g_io_context, ws_listener.host().toString());
                g_ws_listener = uds_ws_listener;
                g_server->attach_listener(std::static_pointer_cast<bonefish::rawsocket_listener>(uds_ws_listener));
            }
            break;
            case somi::net::Scheme::Type::ws:
            {
                std::shared_ptr<bonefish::tcp_ws_listener> tcp_ws_listener
                    = std::make_shared<bonefish::tcp_ws_listener>(*g_io_context,
                        boost::asio::ip::make_address(ws_listener.host().tcp_hostname()),
                        ws_listener.port().tcp_port());
                g_ws_listener = tcp_ws_listener;
                g_server->attach_listener(std::static_pointer_cast<bonefish::rawsocket_listener>(tcp_ws_listener));
            }
            break;
            default:
                break;
        }
    }
    catch (const std::exception&)
    {
        return false;
    }

    return true;
}

boost::asio::io_context& get_io_context()
{
    return *g_io_context;
}

bool start_io()
{
    if (g_io_context == nullptr)
        return false;

    // создаём экземпляр защитника от преджевременного выхода из boost::asio::io_context::run
    g_io_work_guard = std::make_unique<boost::asio::executor_work_guard<boost::asio::io_context::executor_type>>(
        boost::asio::make_work_guard(*g_io_context));
    // создаём поток в котором запущены процессы контекста asio
    g_worker = std::make_unique<somi::parallel::fworker>(0,
        [](auto& w)
        {
            // зацикливаем вызов io_context::run потому что он может быть прерван исключением
            while (!w.cancelled())
            {
                try
                {
                    g_io_context->run();
                }
                catch (const std::exception& e)
                {
                    // необработанные исключения ASIO свалятся сюда
                    somiVLOG_ERR("io context exception: %s", e.what());
                }
            }
        });
    g_worker->start("wamp");

    return true;
}

bool start_server()
{
    if (g_server == nullptr)
        return false;

    try
    {
        g_server->start();
    }
    catch (const std::exception& e)
    {
        somiVLOG_ERR("WAMP router start exception: %s", e.what());
    }

    return true;
}

bool start()
{
    // временно, отладка
    bonefish::trace::set_enabled(true);

    bool si = start_io();
    bool ss = start_server();
    return ss && si;
}

bool stop_server()
{
    if (g_server == nullptr)
        return false;

    try
    {
        g_server->shutdown();
    }
    catch (const std::exception& e)
    {
        somiVLOG_ERR("WAMP router shutdown exception: %s", e.what());
    }

    return true;
}

somi::net::Address get_raw_listener_url()
{
    if (g_raw_listener == nullptr)
        return {};
    return g_raw_listener->url();
}

somi::net::Address get_ws_listener_url()
{
    if (g_ws_listener == nullptr)
        return {};
    return g_ws_listener->url();
}

bool stop_io()
{
    if (g_io_context == nullptr)
        return false;

    // заранее уведомляем исполнителя контекста ASIO
    if (g_worker != nullptr)
    {
        g_worker->cancel();
    }

    // удаляем защитника от нежелательной остановки обработчика IO
    g_io_work_guard.reset();
    // останавливаем цикл обработки IO
    g_io_context->stop();

    // все уведомлены об окончании работы, ждём
    if (g_worker != nullptr)
    {
        g_worker->join();
        g_worker.reset();
    }

    return true;
}

bool stop()
{
    bool ss = stop_server();
    bool si = stop_io();
    return ss && si;
}

void free()
{
    g_server.reset();
    g_raw_listener.reset();
    g_ws_listener.reset();
    g_io_context.reset();
}

}  // namespace wamp
}  // namespace somi