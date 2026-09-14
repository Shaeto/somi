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

#ifndef NSSOMI_WAMP_CLIENT_H
#define NSSOMI_WAMP_CLIENT_H

#include <somi/interface/app.h>
#include <somi/logfactory.h>
#include <somi/parallel/worker.h>
#include <somi/net/address.h>
#include <somi/wamp/session.h>
#include <somi/wamp/publication.h>
#include <somi/uniqlist.h>

#include <boost/asio/io_context.hpp>
#include <boost/thread/future.hpp>
#include <boost/chrono.hpp>

#include <autobahn/autobahn.hpp>

#include <atomic>
#include <memory>
#include <chrono>

namespace somi
{

namespace wamp
{

/* класс обеспечивающий представительство СОМИ в пространстве WAMP маршрутизатора
 * с автоматизацией процесса подключения, поддержки связи и очередью сообщений
 * основные задачи клиента:
 *   - посылка уведомлений об изменениях конфигурационных свойств раутера
 *   - посылка уведомлений об обновленях статистических полей раутера
 *   - регистрация и исполнение RPC методов автоматизации
 */

class client : public std::enable_shared_from_this<client>,
               public somi::app::IMessaging,
               public somi::parallel::worker,
               public somi::parallel::waiting,
               public SomiLogger
{
private:
    // фиктивная риватная структура использование которой
    // позволяет ограничить доступ до конструктора
    struct Key
    {
        explicit Key() = default;
    };

public:
    // перечисление возможных состояний подключения клиента
    enum class state : uint8_t
    {
        NONE,
        INITIALISING,
        CONNECTING,
        JOINING,
        JOINED,
        LEAVING,
        CLOSING,
        CLOSED,
        DESTROYING,
        EXCEPTION
    };

    // перечисление описывающее качество учётных данных клиента
    enum class auth_state : uint8_t
    {
        // неизвестно
        NONE,
        // принято WAMP маршрутизатором
        OK,
        // отказано, возможно требуется замена
        DENIED
    };

    // конструктор недоступный никому
    explicit client(Key,
        const SomiLogger& logger,
        boost::asio::io_context& io,
        somi::net::Address router_addr,
        std::string router_realm,
        std::string authmethod,
        std::string authid,
        std::string authsecret,
        std::string topic_prefix,
        unsigned int connect_timeout,
        unsigned int channel_timeout);

    client(const client&) = delete;
    client& operator=(const client&) = delete;

    // создавать экземпляр можно только через этот фабричный метод
    template<typename... Args>
    static std::shared_ptr<client> create(Args&&... args)
    {
        return std::make_shared<client>(Key{}, std::forward<Args>(args)...);
    }

    virtual ~client() override;

    void cancel() override
    {
        somi::parallel::worker::cancel();
        wakeup();
    }

    // разрешить начать поддерживать соединение с WAMP маршрутизатором и отправлять сообщения
    void enable()
    {
        m_enable_connection.store(true, std::memory_order_relaxed);
        wakeup();
    }

    // прекратить текущее соединение с WAMP маршрутизатором и прекратить его поддержку
    void disable()
    {
        m_enable_connection.store(false, std::memory_order_relaxed);
        wakeup();
    }

    // разрешить/запретить использование префикса для имён топиков
    void set_use_prefix(bool use)
    {
        m_use_prefix.store(use, std::memory_order_relaxed);
    }

    // клиент имеет активную WAMP сессию и рабочий канал связи ?
    bool is_connected() const
    {
        return m_transport && m_transport->is_connected() && m_session && m_session->is_running()
            && m_is_joined.load(std::memory_order_relaxed);
    }

    // публикация документа
    somi::app::IMessaging::pub_id_t publish(
        const std::string& topic, const std::string& event, const std::string& urn, const std::string& message) override;
    somi::app::IMessaging::pub_id_t publish(
        const std::string& topic, const std::string& event, const Json::Value& document) override;
    somi::app::IMessaging::pub_id_t publish(
        const std::string& topic, const std::string& event, Json::Value&& document) override;

    somi::app::IMessaging::sub_id_t subscribe(const std::string& topic, somi::app::IMessaging::event_handler handler) override;
    bool is_subscribed(const sub_id_t& id) const override;
    bool is_subscription_active(const sub_id_t& id, std::optional<std::string>& sub_error) const override;
    void unsubscribe(const somi::app::IMessaging::sub_id_t& id) override;

    // вспомогательный методы для получения shared_ptr на somi::app::IMessaging
    std::shared_ptr<somi::app::IMessaging> shared_as_IMessaging();

    state get_state() const
    {
        return m_state;
    }

    auth_state get_auth_state() const
    {
        return m_auth_state;
    }

    // формирование имени канала
    std::string make_topic(const std::string& name) const
    {
        // это настолько редкое событие что допустимо использовать relaxed
        if (m_use_prefix.load(std::memory_order_relaxed))
        {
            return m_topic_prefix + name;
        }
        return name;
    }

protected:
    template<typename... Args>
    boost::future<void> safe_publish(const std::string& topic, Args&&... args);

    template<typename... Args>
    boost::future<autobahn::wamp_call_result> safe_call(const std::string& procedure, Args&&... args);

    // можно устанавливать связь ?
    bool is_enabled() const
    {
        return m_enable_connection.load(std::memory_order_relaxed);
    }

    // запросить создание соединения клиента с WAMP маршрутизатором
    void start_wamp_session(const std::string& authmethod, const std::string& authid, const std::string& authsecret);

    // запросить завершение связи клиента с WAMP маршрутизатором
    void stop_wamp_session();

    /** цикл ожидание результатов от будущего с таймаутом на общее время выполнения и
     * с проверкой команды на прекращение работы экземпляра клиента
     * @param fut - объект будущего результат которого мы ждём
     * @param timeout - опциональный общий таймаут (ms) ожидания, если 0 - выключен
     * @param cycle_time_ms - длительность цикла ожидания (ms), если 0 то берётся базовый от класса
     * @return true если дождались события, false если таймаут или объекту пора завершиться
     */
    template<typename T>
    bool waitFutureReady(boost::future<T>& fut, unsigned int timeout = 0, unsigned int cycle_time_ms = 0) const
    {
        std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);

        // даём возможность будущему перед проверкой команды на остановку
        do
        {
            switch (fut.wait_for(boost::chrono::milliseconds(cycle_time_ms > 0 ? cycle_time_ms : waiting_cycle_time_ms())))
            {
                case boost::future_status::deferred:
                case boost::future_status::ready:
                    return true;
                case boost::future_status::timeout:
                    break;
            }
        } while (!cancelled() && (timeout == 0 || std::chrono::steady_clock::now() < deadline));

        return false;
    }

private:
    void handle_disconnect(const std::string& reason);

    // цикл отправки сообщений и управления состоянием соединения с WAMP маршрутизатором
    void run() override final;

    // отправка публикаций из очереди
    void publishing();

    // поддержка состояний активных подписок
    void subscribing();

    // флаг разрешения поддерживать соединение с маршрутизатором
    std::atomic<bool> m_enable_connection;
    // состояние подключенности клиента к WAMP
    std::atomic<bool> m_is_joined;
    // описание состояния клиента
    std::atomic<state> m_state;
    // информация об аутентификации клиента
    std::atomic<auth_state> m_auth_state;
    // контекст ASIO
    boost::asio::io_context& m_io;
    // адрес для подключения к WAMP маршрутизатора
    somi::net::Address m_router_addr;
    // имя царства WAMP маршрутизатора
    std::string m_router_realm;
    // метод аутентификации ("anonymous", "ticket", "wampcra", ...)
    std::string m_authmethod;
    // идентификатор клиента для авторизации
    std::string m_authid;
    // секретная фраза клиента для авторизации
    std::string m_authsecret;
    // префикс топиков
    std::string m_topic_prefix;
    // использовать префикс для имён топиков?
    std::atomic<bool> m_use_prefix;
    // транспортный таймаут подключения к серверу
    unsigned int m_connect_timeout;
    // таймаут на вызовы WAMP сессии (handshake, challenge, publish, ...)
    unsigned int m_channel_timeout;
    // транспорт для передачи данных серверу WAMP
    std::shared_ptr<autobahn::wamp_transport> m_transport;
    // сессия связи с WAMP маршрутизатором
    std::shared_ptr<somi::wamp::authenticated_session> m_session;

    /** ПУБЛИКАЦИИ **/
    // блокировка очереди сообщений
    std::mutex m_pub_queue_mutex;
    // генератор идентификаторов запросов на публикацию
    somi::app::IMessaging::pub_id_t m_pub_request_id;
    // текущий список активных публикаций
    std::unordered_map<somi::app::IMessaging::pub_id_t, somi::wamp::publication> m_publications;
    // очередь документов на публикацию
    somi::UniqueList<std::string, somi::app::IMessaging::pub_id_t> m_pub_queue;
    // есть активная публикация ?
    std::atomic<bool> m_pub_active;

    /** ПОДПИСКИ **/
    // блокировка списка подписчиков
    mutable std::shared_mutex m_sub_mutex;
    // генератор идентификаторов запросов на подписку
    somi::app::IMessaging::sub_id_t m_sub_request_id;

    // информация о подписчике вызвавшем метод subscribe(...)
    struct subscriber
    {
        // имя канала на который запрошена подписка
        std::string topic;
        // функция обработки события
        somi::app::IMessaging::event_handler event_handler;
        // идентификатор подписчика в рамках модели данного клиента (не WAMP)!
        somi::app::IMessaging::sub_id_t sub_id;
    };

    // основное хранилище данных подписчиков
    std::list<subscriber> m_subscribers_list;

    // карта подписчиков по идентификаторам
    std::unordered_map<somi::app::IMessaging::sub_id_t, typename decltype(m_subscribers_list)::const_iterator>
        m_subscribers_map;

    // информация о подписке оформленной на WAMP маршрутизаторе
    struct subscription
    {
        std::string topic;
        // WAMP подписка если она оформлена
        std::optional<autobahn::wamp_subscription> wamp_sub;
        // WAMP ошибка произошедшая в процессе подписания
        std::optional<std::string> wamp_error;
        // список подписчиков
        std::list<typename decltype(m_subscribers_list)::const_iterator> subscribers;
    };

    // список WAMP подписок по топикам
    std::unordered_map<std::string, subscription> m_subscriptions;
    // есть активное подписывание ?
    std::atomic<bool> m_sub_active;
};

}  // namespace wamp
}  // namespace somi

#include "client.ipp"
#endif  // NSSOMI_WAMP_CLIENT_H