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
