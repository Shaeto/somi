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

#ifndef NSSOMI_ERROR_H
#define NSSOMI_ERROR_H

#include <dcmtk/ofstd/ofcond.h>

struct OFConditionConst;

const unsigned short OFM_somiscu = 1024 + 0;
const unsigned short OFM_somicond = 1024 + 1;
const unsigned short OFM_somirepr = 1024 + 2;
const unsigned short OFM_somiwapi = 1024 + 3;
const unsigned short OFM_somiscript = 1024 + 4;
const unsigned short OFM_somidocs = 1024 + 5;
const unsigned short OFM_fs = 1024 + 6;
const unsigned short OFM_somiprops = 1024 + 7;
const unsigned short OFM_somidata = 1024 + 8;
const unsigned short OFM_somitran = 1024 + 9;
const unsigned short OFM_somistor = 1024 + 10;
const unsigned short OFM_somibase = 1024 + 11;
const unsigned short OFM_somidicom = 1024 + 12;
const unsigned short OFM_sominet = 1024 + 13;
const unsigned short OFM_somihl7 = 1024 + 14;
const unsigned short OFM_somicrypto = 1024 + 15;
const unsigned short OFM_somihttp = 1024 + 16;
const unsigned short OFM_somiauth = 1024 + 17;

const unsigned short EC_SOMI_QRLocalDatabaseError = 256;
const unsigned short EC_SOMI_QRLevelIncompatibility = 257;
const unsigned short EC_SOMI_NonUnqueKeyFound = 258;
const unsigned short EC_SOMI_MoreThanOneUnqueKeysFound = 259;
const unsigned short EC_SOMI_NoKeyFound = 260;
const unsigned short EC_SOMI_KeyFoundBeyondLevel = 261;
const unsigned short EC_SOMI_CertificateNotFound = 262;
const unsigned short EC_SOMI_PrivateKeyNotFound = 263;
const unsigned short EC_SOMI_CertificateChainNotFound = 264;
const unsigned short EC_SOMI_OpenSSLError = 265;

const unsigned short EWebAPICond_InstanceNotFound = 0;
const unsigned short EWebAPICond_InvalidParameter = 1;
const unsigned short EWebAPICond_StreamError = 2;

const unsigned short EStorage_OpenFailed = 13;

/// Commitment operation will be completed later
extern const OFConditionConst EC_WaitingForCommitmentData;

/// Invalid credentials
extern const OFConditionConst EC_InvalidCredentials;

/// HTTP transport error
extern const OFConditionConst EC_HTTPerror;

/// Could not create bucket or storage
extern const OFConditionConst EC_Bucketerror;

/// Could not upload data object
extern const OFConditionConst EC_Uploaderror;

/// Could not create payload
extern const OFConditionConst EC_Loadpayloaderror;

#endif
