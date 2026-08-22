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

#include <somi/client.h>
#include <somi/globals.h>
#include <somi/authman.h>
#include <somi/logfactory.h>
#include <somi/wamp/library.h>
#include <somi/wamp/client.h>

#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/properties/urn.h>

namespace somi
{

namespace app
{

static const unsigned CLIENT_SLEEP_CYCLE_TIME_MS = 1000;

client::client(const SomiLogger& logger)
: somi::parallel::worker(0)
, somi::parallel::waiting(CLIENT_SLEEP_CYCLE_TIME_MS)
, SomiLogger(logger)
{
}

void client::run()
{
    subscribe_properties();

    while (!cancelled())
    {
        check_local_wamp();
        wait();
    }
    disconnect_local_wamp();
    unsubscribe_properties();
}

void client::check_local_wamp()
{
    bool reconnect_required = false;

    {
        std::unique_lock lock(m_local_wamp_mtx);
        reconnect_required
            = m_local_wamp == nullptr || m_local_wamp->get_auth_state() == somi::wamp::client::auth_state::DENIED;
    }

    if (reconnect_required)
    {
        disconnect_local_wamp();
        connect_local_wamp();
    }
}

OFCondition client::connect_local_wamp()
{
    std::string my_ticket;

    _somiVLOG_INFO("Connecting to local wamp router: %s", somi::wamp::get_raw_listener_url().toString().c_str());

    // запрашиваем текущий токен суперадминистратора
    OFCondition cond = getAuthorisationManager()->auth_get_supervisor_token(my_ticket);
    if (cond.bad())
    {
        _somiVLOG_INFO("Unable to get supervisor access token: %s", cond.text());
        return cond;
    }

    unsigned int connect_timeout = 5000;
    unsigned int channel_timeout = 5000;

    std::unique_lock lock(m_local_wamp_mtx);
    // создаём подключение к локальному WAMP маршрутизатору
    m_local_wamp = somi::wamp::client::create(*this,
        somi::wamp::get_io_context(),
        somi::wamp::get_raw_listener_url(),
        "somi",     // имя царства (realm)
        "ticket",   // метод аутентификации
        "somid",    // идентификатор аутентификации
        my_ticket,  // билет аутентификации
        "somi.",    // префикс для имён тем каналов посвященных СОМИ
        connect_timeout,
        channel_timeout);

    m_local_wamp->start();
    m_local_wamp->enable();

    return EC_Normal;
}

OFCondition client::disconnect_local_wamp()
{
    std::unique_lock lock(m_local_wamp_mtx);
    if (m_local_wamp)
    {
        _somiVLOG_INFO("Disconnecting from local wamp router: %s", somi::wamp::get_raw_listener_url().toString().c_str());
        m_local_wamp->disable();
        m_local_wamp->stop();
        m_local_wamp.reset();
    }

    return EC_Normal;
}

void client::subscribe_properties()
{
    m_properties_subs = std::make_unique<somi::props::subscriptions>(getPropertiesManager()->subscribe_all("client",
        "properties.",
        [this](auto event, const auto& topic, const auto& urn, auto&& data)
        {
            std::unique_lock lock(m_local_wamp_mtx);
            if (m_local_wamp)
            {
                m_local_wamp->publish(topic, somi::props::to_string(event), urn, data);
            }
        }));
}

void client::unsubscribe_properties()
{
    m_properties_subs.reset();
}

client::~client()
{
}

}  // namespace app
}  // namespace somi
