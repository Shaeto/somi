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

Manager::Manager(std::chrono::milliseconds update_event_freq)
: somi::parallel::worker(0)
, somi::parallel::waiting(MAN_SLEEP_CYCLE_TIME_MS)
, persistence_(update_event_freq)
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
