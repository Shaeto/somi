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

#include <dcmtk/ofstd/ofcond.h>

#include <somi/error.h>
#include <somi/net/error.h>

/* ---------- global condition constants ---------- */

makeOFConditionConst(
    EC_SOMI_NET_OperationInProgress, OFM_sominet, ENetworkCond_OperationInProgress, OF_ok, "Operation in progress");
makeOFConditionConst(
    EC_SOMI_NET_NoIncomingRequests, OFM_sominet, ENetworkCond_NoIncomingRequests, OF_ok, "No incoming requests (timeout)");
makeOFConditionConst(
    EC_SOMI_NET_ReadTimeoutExpired, OFM_sominet, ENetworkCond_ReadTimeoutExpired, OF_error, "Network read timeout expired");
makeOFConditionConst(
    EC_SOMI_NET_WriteTimeoutExpired, OFM_sominet, ENetworkCond_WriteTimeoutExpired, OF_error, "Network write timeout expired");
makeOFConditionConst(
    EC_SOMI_NET_ConnectionClosed, OFM_sominet, ENetworkCond_ConnectionClosed, OF_error, "Remote side closed the connection");
