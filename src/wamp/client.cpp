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

#include <somi/interface/app.h>
#include <somi/wamp/client.h>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/use_future.hpp>
#include <tuple>

#include <autobahn/wamp_beast_websocket_transport.hpp>

#include <json/msgpack.h>

static const unsigned CLIENT_SLEEP_CYCLE_TIME_MS = 500;

namespace somi
{
namespace wamp
{

client::client(somi::wamp::client::Key,
    const SomiLogger& logger,
    boost::asio::io_context& io,
    somi::net::Address router_addr,
    std::string router_realm,
    std::string authmethod,
    std::string authid,
    std::string authsecret,
    std::string topic_prefix,
    unsigned int connect_timeout,
    unsigned int channel_timeout)
: somi::parallel::worker(0)
, somi::parallel::waiting(CLIENT_SLEEP_CYCLE_TIME_MS)
, SomiLogger(logger)
, m_is_joined(false)
, m_state(state::NONE)
, m_auth_state(auth_state::NONE)
, m_io(io)
, m_router_addr(std::move(router_addr))
, m_router_realm(std::move(router_realm))
, m_authmethod(std::move(authmethod))
, m_authid(std::move(authid))
, m_authsecret(std::move(authsecret))
, m_topic_prefix(std::move(topic_prefix))
, m_use_prefix(true)
, m_connect_timeout(connect_timeout)
, m_channel_timeout(channel_timeout)
, m_session()
, m_pub_request_id(0)
, m_pub_active(false)
, m_sub_request_id(0)
, m_sub_active(false)
{
}

std::shared_ptr<somi::app::IMessaging> client::shared_as_IMessaging()
{
    return std::shared_ptr<somi::app::IMessaging>(shared_from_this(), static_cast<somi::app::IMessaging*>(this));
}

void client::run()
{
    m_state = state::INITIALISING;

    while (!cancelled())
    {
        if (is_enabled())
        {
            if (!is_connected())
            {
                _somiVLOG_INFO("connect to [%s] as [%s] using [%s] auth method",
                    m_router_addr.toString().c_str(),
                    m_authid.c_str(),
                    m_authmethod.c_str());

                try
                {
                    start_wamp_session(m_authmethod, m_authid, m_authsecret);
                }
                catch (const std::exception& e)
                {
                    _somiVLOG_ERR("Failed connect to WAMP: %s", e.what());
                    m_state = state::EXCEPTION;
                }
            }
            else
            {
                subscribing();
                publishing();
            }
        }
        else
        {
            if (is_connected())
            {
                try
                {
                    stop_wamp_session();
                }
                catch (const std::exception& e)
                {
                    _somiVLOG_ERR("Failed disconnect from WAMP: %s", e.what());
                }
            }
        }

        wait();
    }

    // завершаем сессию
    try
    {
        stop_wamp_session();
    }
    catch (const std::exception& e)
    {
        _somiVLOG_ERR("Failed disconnect from WAMP: %s", e.what());
    }

    // удаляем оставшиеся в очереди элементы
    {
        std::unique_lock locker(m_pub_queue_mutex);
        m_pub_queue.clear();
    }

    m_state = state::DESTROYING;
}

void client::publishing()
{
    if (m_pub_active)
        return;

    std::unique_lock locker(m_pub_queue_mutex);
    if (m_pub_queue.size())
    {
        // первый элемент очереди ставим на посылку
        const auto& pub_id = m_pub_queue.front();
        auto pub_it = m_publications.find(pub_id);
        if (pub_it == m_publications.end())
        {
            // так не должно быть, пропала связь между очередью и хранилищем
            // удаляем потеряшку
            m_pub_queue.pop_front();
            return;
        }
        // берём ссылку на документ
        const auto& msg = pub_it->second;

        try
        {
            std::string urn;
            auto urn_json = msg.payload["urn"];
            if (urn_json.isString())
                urn = urn_json.asString();

            std::tuple<std::string, Json::Value> arguments(msg.event, msg.payload);
            auto weak_self = weak_from_this();
            m_session->publish(make_topic(msg.topic), arguments)
                .then(
                    [this, weak_self, &urn](boost::future<void> f)
                    {
                        auto shared_self = weak_self.lock();
                        try
                        {
                            f.get();

                            if (shared_self)
                            {
                                // публикация завершена успешно
                                {
                                    std::unique_lock locker_(m_pub_queue_mutex);
                                    if (m_pub_queue.size())
                                    {
                                        // удаляем первый элемент очереди который и является
                                        // текущей публикацией
                                        m_pub_queue.pop_front();
                                    }
                                }
                                m_pub_active = false;
                                _somiVLOG_WARN("Published %s", urn.c_str());
                            }
                        }
                        catch (const std::exception& e)
                        {
                            if (shared_self)
                            {
                                _somiVLOG_WARN("Publication %s: %s", urn.c_str(), e.what());
                                m_pub_active = false;
                            }
                            else
                            {
                                somiVLOG_ERR("Publication %s: %s", urn.c_str(), e.what());
                            }
                        }
                    });

            m_pub_active = true;
        }
        catch (const std::exception& e)
        {
            _somiVLOG_ERR("Failed connect to WAMP: %s", e.what());
        }
    }
}

void client::subscribing()
{
    if (m_sub_active)
        return;

    std::shared_lock locker(m_sub_mutex);
    // проходим по WAMP подпискам
    for (const auto& [topic, sub] : m_subscriptions)
    {
        if (!sub.wamp_sub.has_value())
        {
            // WAMP подписка еще не создана
            try
            {
                auto weak_self = weak_from_this();
                m_session
                    ->subscribe(make_topic(topic),
                        [this, weak_self, topic](const autobahn::wamp_event& event)
                        {
                            auto shared_self = weak_self.lock();
                            if (!shared_self)
                                return;
                            try
                            {
                                std::shared_lock locker_(m_sub_mutex);
                                // ищем запись в WAMP подписках
                                auto wamp_it = m_subscriptions.find(topic);
                                if (wamp_it != m_subscriptions.end())
                                {
                                    for (const auto& handler_it : wamp_it->second.subscribers)
                                    {
                                        handler_it->event_handler(handler_it->sub_id,
                                            { topic, event->argument<std::string>(0), event->argument<Json::Value>(1) });
                                    }
                                }
                            }
                            catch (const std::exception& e)
                            {
                                _somiVLOG_WARN("On event topic %s: %s", topic.c_str(), e.what());
                                m_sub_active = false;
                            }
                        })
                    .then(
                        [this, weak_self, topic](boost::future<autobahn::wamp_subscription> subscribed)
                        {
                            auto shared_self = weak_self.lock();
                            if (!shared_self)
                                return;
                            try
                            {
                                auto subscription_ = subscribed.get();

                                std::unique_lock locker_(m_sub_mutex);
                                // ищем запись в WAMP подписках
                                auto wamp_it = m_subscriptions.find(topic);
                                if (wamp_it != m_subscriptions.end())
                                {
                                    wamp_it->second.wamp_sub = subscription_;
                                }
                                m_sub_active = false;
                                _somiVLOG_WARN("Subscribed %s", topic.c_str());
                            }
                            catch (const std::exception& e)
                            {
                                _somiVLOG_WARN("Subscription %s: %s", topic.c_str(), e.what());
                                // нужно сохранить статус ошибки
                                std::unique_lock locker_(m_sub_mutex);
                                // ищем запись в WAMP подписках
                                auto wamp_it = m_subscriptions.find(topic);
                                if (wamp_it != m_subscriptions.end())
                                {
                                    wamp_it->second.wamp_error = e.what();
                                }
                                m_sub_active = false;
                            }
                        });
                m_sub_active = true;
            }
            catch (const std::exception& e)
            {
                _somiVLOG_ERR("Failed connect to WAMP: %s", e.what());
            }
            break;
        }
    }
}

void client::start_wamp_session(const std::string& authmethod, const std::string& authid, const std::string& authsecret)
{
    bool debug = false;

    m_state = state::CONNECTING;

    switch (m_router_addr.scheme().typeof())
    {
        case somi::net::Scheme::Type::tcp:
        {
            int tcp_port = m_router_addr.tcp_port();
            if (tcp_port < 0)
                throw std::invalid_argument("unsupported address: " + m_router_addr.toString());

            switch (m_router_addr.host().typeof())
            {
                case somi::net::Host::Type::ipv4:
                case somi::net::Host::Type::ipv6:
                    m_transport = std::make_shared<autobahn::wamp_tcp_transport>(m_io,
                        boost::asio::ip::tcp::endpoint(boost::asio::ip::make_address(m_router_addr.host().tcp_hostname()),
                            static_cast<unsigned short>(tcp_port)),
                        debug);
                    break;
                case somi::net::Host::Type::any:
                    m_transport = std::make_shared<autobahn::wamp_tcp_transport>(m_io,
                        boost::asio::ip::tcp::endpoint(
                            boost::asio::ip::make_address("127.0.0.1"), static_cast<unsigned short>(tcp_port)),
                        debug);
                    break;
                default:
                    throw std::invalid_argument("unsupported address: " + m_router_addr.toString());
            }
        }
        break;
        case somi::net::Scheme::Type::unix:
        {
            m_transport = std::make_shared<autobahn::wamp_uds_transport>(
                m_io, boost::asio::local::stream_protocol::endpoint(m_router_addr.host().toString()), debug);
        }
        break;
        case somi::net::Scheme::Type::ws:
        {
            switch (m_router_addr.host().typeof())
            {
                case somi::net::Host::Type::ipv4:
                case somi::net::Host::Type::ipv6:
                case somi::net::Host::Type::hostname:
                    m_transport = std::make_shared<autobahn::wamp_beast_websocket_transport<boost::asio::ip::tcp::socket>>(
                        m_io, m_router_addr, debug);
                    break;
                case somi::net::Host::Type::any:
                    m_transport = std::make_shared<autobahn::wamp_beast_websocket_transport<boost::asio::ip::tcp::socket>>(
                        m_io, m_router_addr.host("127.0.0.1"), debug);
                    break;
                default:
                    throw std::invalid_argument("unsupported address: " + m_router_addr.toString());
            }
        }
        break;
        case somi::net::Scheme::Type::wsunix:
        {
            m_transport
                = std::make_shared<autobahn::wamp_beast_websocket_transport<boost::asio::local::stream_protocol::socket>>(
                    m_io, m_router_addr, debug);
        }
        break;
        default:
            throw std::invalid_argument("unsupported address: " + m_router_addr.toString());
    }

    m_session = std::make_shared<somi::wamp::authenticated_session>(m_io, authsecret);
    m_transport->attach(std::static_pointer_cast<autobahn::wamp_transport_handler>(m_session));

    try
    {
        boost::future<void> connect_future = m_transport->connect();
        if (!waitFutureReady(connect_future, m_connect_timeout))
            throw std::runtime_error("connect timeout or cancelled");
        connect_future.get();
        _somiVLOG_DEBUG("Connected to: %s", m_router_addr.toString().c_str());

        m_state = state::JOINING;
        boost::future<void> start_future = m_session->start();
        if (!waitFutureReady(start_future, m_channel_timeout))
            throw std::runtime_error("start timeout or cancelled");
        start_future.get();
        _somiLOG_DEBUG("Session started");

        // РЕШИТЬ: нужен ли анонимный метод по умолчанию ?
        std::vector<std::string> authmethods = { "anonymous" };
        if (authmethod != "anonymous")
        {
            authmethods.push_back(authmethod);
        }
        boost::future<uint64_t> join_future = m_session->join(m_router_realm, authmethods, authid);
        if (!waitFutureReady(join_future, m_channel_timeout))
            throw std::runtime_error("join timeout or cancelled");
        auto session_id = join_future.get();

        m_state = state::JOINED;
        _somiVLOG_DEBUG("Successfully joined realm! Session ID: %s", std::to_string(session_id).c_str());
        m_is_joined = true;
        m_auth_state = auth_state::OK;
    }
    catch (const std::exception& e)
    {
        _somiVLOG_ERR("wamp connect: %s", e.what());
        if (std::string_view{ e.what() }.starts_with("wamp.error.auth"))
        {
            m_auth_state = auth_state::DENIED;
        }
        throw;
    }
}

void client::stop_wamp_session()
{
    try
    {
        if (m_session)
        {
            m_state = state::LEAVING;
            auto leave_future = m_session->leave();
            if (!waitFutureReady(leave_future, m_channel_timeout))
                throw std::runtime_error("timeout or cancelled");
            _somiVLOG_DEBUG("left session: %s", leave_future.get().c_str());

            m_state = state::CLOSING;
            auto stop_future = m_session->stop();
            if (!waitFutureReady(stop_future, m_channel_timeout))
                throw std::runtime_error("timeout or cancelled");
            stop_future.get();
            _somiLOG_DEBUG("stopped session");

            m_session.reset();
        }
        if (m_transport)
        {
            auto disconnect_future = m_transport->disconnect();
            if (!waitFutureReady(disconnect_future, m_channel_timeout))
                throw std::runtime_error("timeout or cancelled");
            disconnect_future.get();
            m_transport.reset();
            _somiLOG_DEBUG("disconnected");
        }
        m_state = state::CLOSED;
        m_is_joined = false;
    }
    catch (const std::exception& e)
    {
        m_is_joined = false;
        m_state = state::EXCEPTION;
        _somiVLOG_ERR("wamp disconnect: %s", e.what());
        throw;
    }
}

void client::handle_disconnect(const std::string& reason)
{
    m_is_joined = false;
    _somiVLOG_ERR("[Disconnect detected] %s", reason.c_str());

    // Принудительно закрываем транспорт, чтобы ускорить вызов цепочки реконнекта в start()
    if (m_transport && m_transport->is_connected())
    {
        try
        {
            m_transport->disconnect().get();
        }
        catch (const std::exception& e)
        {
            _somiVLOG_ERR("Disconnect error: %s", e.what());
        }
    }
}

somi::app::IMessaging::pub_id_t client::publish(
    const std::string& topic, const std::string& event, const std::string& urn, const std::string& message)
{
    std::unique_lock lock(m_pub_queue_mutex);
    // формируем идентификатор
    auto pub_id = ++m_pub_request_id;
    // сохраняем документ в хранилище
    Json::Value doc = Json::objectValue;
    doc["urn"] = urn;
    doc["value"] = message;
    m_publications.try_emplace(pub_id, publication_type::message, topic, event, std::move(doc));
    // добавляем идентификатор публикации в очередь отправки
    m_pub_queue.push_back(topic + urn,
        pub_id,
        [this]([[maybe_unused]] const auto& urn_, const auto& pub_id_)
        {
            // если идёт замещение предыдущей версии документа в очереди удаляем его из хранилища
            m_publications.erase(pub_id_);
        });
    wakeup();
    return pub_id;
}

somi::app::IMessaging::pub_id_t client::publish(const std::string& topic, const std::string& event, const Json::Value& document)
{
    std::unique_lock lock(m_pub_queue_mutex);
    // формируем идентификатор
    auto pub_id = ++m_pub_request_id;
    // ищем идентификатор документа
    std::string urn;
    auto urn_json = document["urn"];
    if (urn_json.isString())
        urn = urn_json.asString();
    // сохраняем документ в хранилище
    m_publications.try_emplace(pub_id, publication_type::message, topic, event, document);

    // добавляем идентификатор публикации в очередь отправки
    m_pub_queue.push_back(topic + urn,
        pub_id,
        [this]([[maybe_unused]] const auto& urn_, const auto& pub_id_)
        {
            // если идёт замещение предыдущей версии документа в очереди удаляем его из хранилища
            m_publications.erase(pub_id_);
        });
    wakeup();
    return pub_id;
}

somi::app::IMessaging::pub_id_t client::publish(const std::string& topic, const std::string& event, Json::Value&& document)
{
    std::unique_lock lock(m_pub_queue_mutex);
    // формируем идентификатор
    auto pub_id = ++m_pub_request_id;
    // ищем идентификатор документа
    std::string urn;
    auto urn_json = document["urn"];
    if (urn_json.isString())
        urn = urn_json.asString();
    // сохраняем документ в хранилище
    m_publications.try_emplace(pub_id, publication_type::message, topic, event, std::move(document));
    // добавляем идентификатор публикации в очередь отправки
    m_pub_queue.push_back(topic + urn,
        pub_id,
        [this]([[maybe_unused]] const auto& urn_, const auto& pub_id_)
        {
            // если идёт замещение предыдущей версии документа в очереди удаляем его из хранилища
            m_publications.erase(pub_id_);
        });
    wakeup();
    return pub_id;
}

somi::app::IMessaging::sub_id_t client::subscribe(const std::string& topic, somi::app::IMessaging::event_handler handler)
{
    std::unique_lock lock(m_sub_mutex);
    // формируем идентификатор
    auto sub_id = ++m_sub_request_id;
    // сохраняем подписчика
    const auto list_it = m_subscribers_list.emplace(m_subscribers_list.end(), topic, handler, sub_id);
    // регистрируем в таблице быстрого поиска по id
    m_subscribers_map.try_emplace(sub_id, list_it);

    // уже был интерес к такому топику ?
    auto topic_it = m_subscriptions.find(topic);
    if (topic_it == m_subscriptions.end())
    {
        // создаём новую запись для WAMP подписки
        m_subscriptions.try_emplace(topic, topic, std::nullopt, std::nullopt, decltype(subscription::subscribers){ list_it });
        // TODO: инициировать запрос WAMP маршрутизатора прямо тут ?
    }
    else
    {
        // добавляем подписчика в существующую WAMP подписку
        topic_it->second.subscribers.push_back(list_it);
    }

    return sub_id;
}

bool client::is_subscribed(const sub_id_t& id) const
{
    std::shared_lock locker(m_sub_mutex);
    auto it = m_subscribers_map.find(id);
    return it != m_subscribers_map.end();
}

bool client::is_subscription_active(const sub_id_t& id, std::optional<std::string>& sub_error) const
{
    std::shared_lock locker(m_sub_mutex);
    // ищем заявку на установку подписки в списках
    auto map_it = m_subscribers_map.find(id);
    if (map_it == m_subscribers_map.end())
        return false;
    // заявка нашлась, берём структуру хранящую поля заявкм
    auto wamp_it = m_subscriptions.find(map_it->second->topic);
    if (wamp_it == m_subscriptions.end())
    {
        // такого быть не может - это нарушение связности данных
        return false;
    }
    if (wamp_it->second.wamp_sub.has_value())
    {
        // есть идентифкатор подписка выданный WAMP маршрутизатором
        return true;
    }
    // если есть описание произошедшей ошибки - возвращаем
    if (wamp_it->second.wamp_error.has_value())
        sub_error = wamp_it->second.wamp_error;
    return false;
}

void client::unsubscribe(const somi::app::IMessaging::sub_id_t& id)
{
    std::unique_lock lock(m_sub_mutex);
    auto map_it = m_subscribers_map.find(id);
    if (map_it == m_subscribers_map.end())
        return;

    // ищем запись в WAMP подписках
    auto wamp_it = m_subscriptions.find(map_it->second->topic);
    if (wamp_it != m_subscriptions.end())
    {
        // удаляем из списка получателей данных события
        // да, медленно но пока так, метод, теоретически, редко вызываемый
        auto sub_it = std::find_if(wamp_it->second.subscribers.begin(),
            wamp_it->second.subscribers.end(),
            [&map_it](const auto& v)
            {
                return map_it->second == v;
            });
        if (sub_it != wamp_it->second.subscribers.end())
        {
            wamp_it->second.subscribers.erase(sub_it);
        }

        // TODO: запрашивать разрегистрацию на WAMP прямо тут ?
        // if (wamp_it->second.subscribers.empty())
    }
    // удаляем из основного хранилища подписчиков
    m_subscribers_list.erase(map_it->second);
    // удаляем из таблицы быстрого доступа по id
    m_subscribers_map.erase(map_it);
}

client::~client()
{
    m_session.reset();
    m_transport.reset();
}

}  // namespace wamp
}  // namespace somi
