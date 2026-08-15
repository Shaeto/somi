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
