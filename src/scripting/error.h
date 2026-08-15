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

#ifndef NSSOMI_LUA_ERROR_H
#define NSSOMI_LUA_ERROR_H

// reserved condition codes for scripting engine error messages
const unsigned short EScriptCond_ShortStack        = 0x0100;
const unsigned short EScriptCond_SyntaxError       = 0x0102;
const unsigned short EScriptCond_LoadFileFailed    = 0x0103;
const unsigned short EScriptCond_ExecFailed	   = 0x0104;
const unsigned short EScriptCond_DocumentFailed	   = 0x0105;
const unsigned short EScriptCond_StateStoreFailed  = 0x0106;

#endif
