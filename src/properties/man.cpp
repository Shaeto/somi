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

// включаем код метода subscribe_all()
#include <somi/properties/g/man_sub_all.inl>
