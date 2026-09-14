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
