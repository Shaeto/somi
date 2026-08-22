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