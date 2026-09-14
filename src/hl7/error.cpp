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
