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

unsigned int Connection::getTransferTimeout() const
{
    return 0;
}

const somi::net::Scheme& Connection::getTransferScheme() const
{
    return m_transfer_scheme;
}

}
}
