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

#include <somi/properties/man.h>
#include <somi/properties/entities.h>
#include <somi/properties/urn.h>
#include <somi/properties/names.h>
#include <chrono>

#include <somi/properties/json_aeaclentry.h>

namespace somi
{

namespace props
{

static constexpr unsigned MAN_SLEEP_CYCLE_TIME_MS = 300;

Manager::Manager() : somi::parallel::worker(0), somi::parallel::waiting(MAN_SLEEP_CYCLE_TIME_MS)
{
}

Manager::~Manager()
{
}

subscriptions Manager::subscribe_all(
    const std::string& listener_id_prefix, const std::string& topic_prefix, somi::props::subscription::handler_t handler)
{
    subscriptions subs;

    subs.push_back(std::make_unique<somi::props::table_subscription<somi::props::TableEntity<somi::props::AeACLTable>>>(
        listener_id_prefix + std::string{ somi::props::name::aeACLTable },
        topic_prefix + std::string{ somi::props::name::aeACLTable },
        std::string{ somi::props::urn::aeACLTable },
        persistence_.get_aeACLTable(),
        std::move(handler)));

    return subs;
}

void Manager::run()
{
    while (!cancelled())
    {
        persistence_.dispatchEvents();
        wait();
    }
}

}
}