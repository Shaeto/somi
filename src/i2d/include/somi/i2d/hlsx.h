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

#ifndef NSSOMI_I2D_HLSX_H
#define NSSOMI_I2D_HLSX_H

#define DCM_HOLOGIC_SCO_SoftwareVersion             DcmTagKey(0x7E01, 0x1001) /* HOLOGIC SCO, SQ, Software version */
#define DCM_HOLOGIC_SCO_ImagingDataType             DcmTagKey(0x7E01, 0x1002) /* HOLOGIC SCO, SQ, Imaging data type */
#define DCM_HOLOGIC_SCO_FullImageResolution         DcmTagKey(0x7E01, 0x1010) /* HOLOGIC SCO, SQ, Full imaging resolution */
#define DCM_HOLOGIC_SCO_LowerImageResolution        DcmTagKey(0x7E01, 0x1011) /* HOLOGIC SCO, SQ, Lower imaging resolution */
#define DCM_HOLOGIC_SCO_ImagingData                 DcmTagKey(0x7E01, 0x1012) /* HOLOGIC SCO, OB, Imaging data */
#define DCM_HOLOGIC_SCO_HLXPXmlData                 DcmTagKey(0x0019, 0x1063) /* HOLOGIC SCO, OB, XML existing in HLXP format*/

#endif
