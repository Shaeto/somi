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

#include <somi/net/connection.h>
#include <functional>

namespace somi
{

namespace net
{
class Scheme;

bool Connection::canContinue() const
{
    return m_fnContinue ? m_fnContinue(*this, 0) : true;
}

int Connection::getTransferTimeout() const
{
    return 0;
}

const somi::net::Scheme& Connection::getTransferScheme() const
{
    return m_transfer_scheme;
}

}
}
