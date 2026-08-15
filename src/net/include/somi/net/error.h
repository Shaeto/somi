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

#ifndef NSSOMI_NETWORK_ERROR_H
#define NSSOMI_NETWORK_ERROR_H

#include <dcmtk/ofstd/ofcond.h>

const unsigned short ENetworkCond_InvalidAddress = 0x0100;
const unsigned short ENetworkCond_CertPrivKeyMismatch = 0x0101;
const unsigned short ENetworkCond_SendFailed = 0x102;
const unsigned short ENetworkCond_RecvFailed = 0x103;
const unsigned short ENetworkCond_OperationInProgress = 0x104;
const unsigned short ENetworkCond_TransportIOError = 0x105;
const unsigned short ENetworkCond_NoIncomingRequests = 0x106;
const unsigned short ENetworkCond_InvalidCertificate = 0x0107;
const unsigned short ENetworkCond_ReadTimeoutExpired = 0x0108;
const unsigned short ENetworkCond_WriteTimeoutExpired = 0x0109;
const unsigned short ENetworkCond_ConnectionClosed = 0x010A;
const unsigned short ENetworkCond_SocketRemoveFailed = 0x010B;

extern const OFConditionConst EC_SOMI_NET_OperationInProgress;
extern const OFConditionConst EC_SOMI_NET_NoIncomingRequests;
extern const OFConditionConst EC_SOMI_NET_ReadTimeoutExpired;
extern const OFConditionConst EC_SOMI_NET_WriteTimeoutExpired;
extern const OFConditionConst EC_SOMI_NET_ConnectionClosed;

#endif
