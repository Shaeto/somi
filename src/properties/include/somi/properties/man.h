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

#ifndef NSSOMI_PROPERTIES_MANAGER_H
#define NSSOMI_PROPERTIES_MANAGER_H

#include <somi/properties/entities.h>
#include <somi/properties/subscription.h>
#include <somi/parallel/worker.h>
#include <chrono>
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
    Manager(std::chrono::milliseconds update_event_freq);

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