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

#ifndef NSSOMI_PROPERTIES_MANAGER_H
#define NSSOMI_PROPERTIES_MANAGER_H

#include <somi/properties/entities.h>
#include <somi/properties/subscription.h>
#include <somi/parallel/worker.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <memory>

namespace somi
{

namespace props
{

class Manager final : public somi::parallel::worker, public somi::parallel::waiting
{
public:
    Manager();

    virtual ~Manager() override;

    void cancel() override
    {
        somi::parallel::worker::cancel();
        wakeup();
    }

    Persistence& persistence()
    {
        return persistence_;
    }

    subscriptions subscribe_all(const std::string& listener_id_prefix,
        const std::string& topic_prefix,
        const somi::props::subscription::handler_t& handler);

protected:
    void run() override;

private:
    Persistence persistence_;
};

}
}
#endif  // NSSOMI_PROPERTIES_MANAGER_H