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

#ifndef NSSOMI_APP_CLIENT_H
#define NSSOMI_APP_CLIENT_H

#include <somi/logfactory.h>
#include <somi/parallel/worker.h>

namespace somi
{

namespace wamp
{
class client;
}

namespace props
{
class subscriptions;
}

namespace app
{

/* класс Pub/Sub/RPC клиента для связи СОМИ с внешним миром приложений
 */

class client : public somi::parallel::worker, public somi::parallel::waiting, public SomiLogger
{
public:
    client(const SomiLogger& logger);

    client(const client&) = delete;
    client& operator=(const client&) = delete;

    virtual ~client() override;

    void cancel() override
    {
        somi::parallel::worker::cancel();
        wakeup();
    }

private:
    void run() override final;

private:
    // блокировка доступа
    std::mutex m_local_wamp_mtx;
    // канал связи с локальным WAMP маршрутизатором
    std::shared_ptr<somi::wamp::client> m_local_wamp;
    // подписка на события от свойств конфигурации
    std::unique_ptr<somi::props::subscriptions> m_properties_subs;

    void check_local_wamp();
    OFCondition connect_local_wamp();
    OFCondition disconnect_local_wamp();
    void subscribe_properties();
    void unsubscribe_properties();
};

}  // namespace app
}  // namespace somi

#endif  // NSSOMI_APP_CLIENT_H