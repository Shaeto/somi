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

#ifndef NSSOMI_DATA_ERRORS_H
#define NSSOMI_DATA_ERRORS_H

const unsigned short ESomiData_DocumentFailed = 0x0100;
const unsigned short ESomiData_StateStoreFailed = 0x101;
const unsigned short ESomiData_NoData = 0x102;
const unsigned short ESomiData_InvalidType = 0x0103;
const unsigned short ESomiData_KeyValuesInitFailed = 0x0104;
const unsigned short ESomiData_KeyValuesGetFailed = 0x0105;
const unsigned short ESomiData_KeyValuesUpdateFailed = 0x0106;
const unsigned short ESomiData_KeyValuesNotFound = 0x0107;

/// condition constant: duplicated table entry
extern const OFConditionConst EC_SomiDataNoData;
extern const OFConditionConst EC_SomiDataInvalidType;
extern const OFConditionConst EC_SomiDataKeyValueNotFound;

#endif // NSSOMI_DATA_ERRORS_H
