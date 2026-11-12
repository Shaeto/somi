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
        [this](auto event, const auto& topic, auto&& data)
        {
            std::unique_lock lock(m_local_wamp_mtx);
            if (m_local_wamp)
            {
                if (event == decltype(event)::kRemove)
                {
                    // пока считаем что при удалении данные уже никого не интересуют
                    m_local_wamp->publish(topic, somi::props::to_string(event), {});
                }
                else
                {
                    m_local_wamp->publish(topic, somi::props::to_string(event), data);
                }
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
