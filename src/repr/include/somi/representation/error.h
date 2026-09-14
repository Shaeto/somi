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

#ifndef NSSOMI_REPR_ERROR_H
#define NSSOMI_REPR_ERROR_H

// reserved condition codes for dicom representation error messages
const unsigned short ERepresentationCond_FailedOpenImage = 0x0100;
const unsigned short ERepresentationCond_FailedClipImage = 0x0101;
const unsigned short ERepresentationCond_FailedScaleImage = 0x0102;
const unsigned short ERepresentationCond_FailedRenderImage = 0x0103;
const unsigned short ERepresentationCond_InvalidBulkPath = 0x0104;
const unsigned short ERepresentationCond_FailedWriteData = 0x0105;
const unsigned short ERepresentationCond_InvalidValue = 0x0106;
const unsigned short ERepresentationCond_InvalidParam = 0x0107;
const unsigned short ERepresentationCond_FailedWriteRequiredSyntax = 0x0108;
const unsigned short ERepresentationCond_NoPixelData = 0x0109;
const unsigned short ERepresentationCond_FailedGetPixelData = 0x010a;
const unsigned short ERepresentationCond_FailedGetFrameFragment = 0x010b;

#endif