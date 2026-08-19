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
#include <somi/wamp/library.h>
#include <somi/wamp/client.h>

namespace somi
{

namespace app
{

static const unsigned CLIENT_SLEEP_CYCLE_TIME_MS = 500;

client::client(const SomiLogger& logger)
: somi::parallel::worker(0)
, somi::parallel::waiting(CLIENT_SLEEP_CYCLE_TIME_MS)
, SomiLogger(logger)
{
}

void client::run()
{
    unsigned int connect_timeout = 5000;
    unsigned int channel_timeout = 5000;

    m_messengers.push_back(somi::wamp::client::create(*this,
        somi::wamp::get_io_context(),
        somi::wamp::get_raw_listener_url(),
        "somi",
        "client1",
        "secret1",
        "somi.",
        connect_timeout,
        channel_timeout)
                               ->shared_as_IMessaging());

    while (!cancelled())
    {
        wait();
    }
}

client::~client()
{
}

}  // namespace app
}  // namespace somi
