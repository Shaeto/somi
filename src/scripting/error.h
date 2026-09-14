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
