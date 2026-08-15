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
