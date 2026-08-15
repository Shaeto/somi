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

#ifndef NSSOMI_I2D_HLSX_H
#define NSSOMI_I2D_HLSX_H

#define DCM_HOLOGIC_SCO_SoftwareVersion             DcmTagKey(0x7E01, 0x1001) /* HOLOGIC SCO, SQ, Software version */
#define DCM_HOLOGIC_SCO_ImagingDataType             DcmTagKey(0x7E01, 0x1002) /* HOLOGIC SCO, SQ, Imaging data type */
#define DCM_HOLOGIC_SCO_FullImageResolution         DcmTagKey(0x7E01, 0x1010) /* HOLOGIC SCO, SQ, Full imaging resolution */
#define DCM_HOLOGIC_SCO_LowerImageResolution        DcmTagKey(0x7E01, 0x1011) /* HOLOGIC SCO, SQ, Lower imaging resolution */
#define DCM_HOLOGIC_SCO_ImagingData                 DcmTagKey(0x7E01, 0x1012) /* HOLOGIC SCO, OB, Imaging data */
#define DCM_HOLOGIC_SCO_HLXPXmlData                 DcmTagKey(0x0019, 0x1063) /* HOLOGIC SCO, OB, XML existing in HLXP format*/

#endif
