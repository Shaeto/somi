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

#ifndef NSSOMI_NETWORK_UTILS_H
#define NSSOMI_NETWORK_UTILS_H

#include <somi/net/address.h>

#include <dcmtk/ofstd/ofcond.h>

namespace somi
{

namespace net
{

class Utils
{
public:
    Utils()
    {
    }

    static OFCondition resolveIPToHostName(const somi::net::Address& source_addr, somi::net::Address& resolved_addr);
};

}
}
#endif /// NSSOMI_NETWORK_UTILS_H