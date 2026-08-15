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

#include <somi/properties/uptime.h>
#include <somi/utils/utils.h>

namespace somi
{

namespace props
{

static uint64_t g_somiUpTime_start = getUpTimeSeconds();

// SOMI uptime
uint64_t SomiUpTime::get() const
{
    return getUpTimeSeconds() - g_somiUpTime_start;
}

void SomiUpTime::set([[maybe_unused]] uint64_t value)
{
}

/// SYS uptime
uint64_t SysUpTime::get() const
{
    return getUpTimeSeconds();
}

void SysUpTime::set([[maybe_unused]] uint64_t value)
{
}

}
}