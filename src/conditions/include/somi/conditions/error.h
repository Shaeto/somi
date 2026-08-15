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

#ifndef NSSOMI_COND_ERROR_H
#define NSSOMI_COND_ERROR_H

// reserved condition codes for condition grammar error messages
const unsigned short EGrammarCond_ShortStack = 0x0100;
const unsigned short EGrammarCond_InvalidOperand = 0x0101;
const unsigned short EGrammarCond_InvalidSyntax = 0x0102;
const unsigned short EGrammarCond_InvalidExpression = 0x0103;
const unsigned short EGrammarCond_InvalidStack = 0x0104;
const unsigned short EGrammarCond_InternalError = 0x0105;
const unsigned short EGrammarCond_IllegalContext = 0x0106;
const unsigned short EGrammarCond_ContextStoreFailed = 0x0107;
const unsigned short EGrammarCond_ContextReadFailed = 0x0108;

#endif
