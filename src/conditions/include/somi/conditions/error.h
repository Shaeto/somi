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
