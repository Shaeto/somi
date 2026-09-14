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

#ifndef NSSOMI_ACTION_ERRORS_H
#define NSSOMI_ACTION_ERRORS_H

// reserved condition codes for configuration engine error messages
const unsigned short EAction_InvalidOperand = 0x0100;
const unsigned short EAction_ShortStack = 0x0101;
const unsigned short EAction_InvalidStack = 0x0102;
const unsigned short EAction_InternalError = 0x0103;
const unsigned short EAction_Promise = 0x0104;
const unsigned short EAction_IllegalContext = 0x0105;
const unsigned short EAction_ContextStoreFailed = 0x0106;
const unsigned short EAction_ContextReadFailed = 0x0107;
const unsigned short EAction_IllegalParameter = 0x0108;
const unsigned short EAction_ScriptLoadFailed = 0x0109;
const unsigned short EAction_ScriptExecutionFailed = 0x010A;
const unsigned short EAction_ReadScriptResultFailed = 0x010B;
const unsigned short EAction_ActionFailed = 0x010C;

/// condition constant: duplicated table entry

#endif  // NSSOMI_ACTION_ERRORS_H
