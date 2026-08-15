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

#include <dcmtk/ofstd/ofcond.h>

#include <somi/error.h>
#include <somi/hl7/error.h>

/* ---------- global condition constants ---------- */

makeOFConditionConst(EC_SOMI_HL7_InvalidMessage, OFM_somihl7, EHL7Cond_InvalidMessage, OF_error, "Invalid HL7 message");
makeOFConditionConst(EC_SOMI_HL7_InvalidMLLP, OFM_somihl7, EHL7Cond_InvalidMLLP, OF_error, "Invalid HL7 MLLP stream");
makeOFConditionConst(EC_SOMI_HL7_CommitError, OFM_somihl7, EHL7Cond_CommitError, OF_error, "Commit Error");
makeOFConditionConst(EC_SOMI_HL7_CommitReject, OFM_somihl7, EHL7Cond_CommitReject, OF_error, "Commit Reject");
makeOFConditionConst(EC_SOMI_HL7_ApplicationError, OFM_somihl7, EHL7Cond_ApplicationError, OF_error, "Application Error");
makeOFConditionConst(EC_SOMI_HL7_ApplicationReject, OFM_somihl7, EHL7Cond_ApplicationReject, OF_error, "Application Reject");
makeOFConditionConst(EC_SOMI_HL7_InvalidACK, OFM_somihl7, EHL7Cond_InvalidACK, OF_error, "Invalid HL7 ACK message");
