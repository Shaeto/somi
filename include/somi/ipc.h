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

#ifndef NSSOMI_IPC_H
#define NSSOMI_IPC_H

#include <somi/vendor.h>

// base timeout for message send/receive in milliseconds
#define DEIPC_TIMEOUT_MSG 1000

// base timeout for IPC connection establishing
#define DEIPC_TIMEOUT_CONNECT 10000

#define IPCADDRESS "/var/run/" VENDOR_SPECIFIC_PATH "/ipcman" /* addr to connect */
#define IPCPORT 34443                                         /* port to connect */

#define IPCC_CHECK_RET(x) \
    if (!x)               \
    return false

#endif
