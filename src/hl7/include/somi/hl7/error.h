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

#ifndef NSSOMI_HL7_ERROR_H
#define NSSOMI_HL7_ERROR_H

const unsigned short EHL7Cond_InvalidMessage = 0x0100;
const unsigned short EHL7Cond_InvalidMLLP = 0x0101;
const unsigned short EHL7Cond_CommitError = 0x0102;
const unsigned short EHL7Cond_CommitReject = 0x0103;
const unsigned short EHL7Cond_ApplicationError = 0x0104;
const unsigned short EHL7Cond_ApplicationReject = 0x0105;
const unsigned short EHL7Cond_InvalidACK = 0x0106;

extern const OFConditionConst EC_SOMI_HL7_InvalidMessage;
extern const OFConditionConst EC_SOMI_HL7_InvalidMLLP;
extern const OFConditionConst EC_SOMI_HL7_CommitError;
extern const OFConditionConst EC_SOMI_HL7_CommitReject;
extern const OFConditionConst EC_SOMI_HL7_ApplicationError;
extern const OFConditionConst EC_SOMI_HL7_ApplicationReject;
extern const OFConditionConst EC_SOMI_HL7_InvalidACK;

#endif