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