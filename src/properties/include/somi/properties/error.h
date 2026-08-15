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
