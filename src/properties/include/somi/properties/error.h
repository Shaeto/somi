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

#ifndef NSSOMI_PROPERTIES_ERRORS_H
#define NSSOMI_PROPERTIES_ERRORS_H

#include <dcmtk/ofstd/ofcond.h>

// reserved condition codes for configuration engine error messages
const unsigned short EPropCond_MissingProperty = 0x0100;
const unsigned short EPropCond_InvalidValue    = 0x0101;
const unsigned short EPropCond_InvalidType     = 0x0102;
const unsigned short EPropCond_IdentifierConflict = 0x103;
const unsigned short EPropCond_EntryNotFound   = 0x0104;
const unsigned short EPropCond_DuplicatedEntry = 0x0105;
const unsigned short EPropCond_WriteFailed     = 0x0106;
const unsigned short EPropCond_ReadFailed      = 0x0107;
const unsigned short EPropCond_InvalidMeta     = 0x0108;
const unsigned short EPropCond_NoData          = 0x0109;
const unsigned short EPropCond_EntryChanged    = 0x010A;

/// condition constant: duplicated table entry
extern const OFConditionConst EC_PropTableDuplicatedEntry;
extern const OFConditionConst EC_PropNoData;
extern const OFConditionConst EC_PropEntryChanged;
extern const OFConditionConst EC_PropEntryNotFound;

#endif // NSSOMI_PROPERTIES_ERRORS_H
