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

#include <somi/net/session.h>

namespace somi
{

namespace net
{
class Address;

Session::Session(uint64_t cid, const somi::net::Address& callingAddress, const somi::net::Address& calledAddress)
: m_callingAddress(callingAddress)
, m_calledAddress(calledAddress)
{
    m_msgId = 0;
    m_start_time = m_end_time = 0;
    m_cid = cid;
}

}
}