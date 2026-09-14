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