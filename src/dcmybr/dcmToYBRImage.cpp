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

#include <somi/dcmybr/dcmToYBRImage.h>
#include <somi/dcmybr/dcmtoybrpxt.h>
#include <dcmtk/dcmimgle/diinpx.h>
#include <dcmtk/dcmimage/dicoimg.h>
#include <dcmtk/dcmimage/dicopx.h>
#include <dcmtk/dcmimgle/diimage.h>
#include <dcmtk/dcmimgle/diutils.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stddef.h>

class DiDocument;


/*----------------*
 *  constructors  *
 *----------------*/

DcmToYBRImage::DcmToYBRImage(const DiDocument* docu) : DiColorImage(docu, EIS_Normal, 3, false /* this is YBR ColorModel */)
{
    if ((Document != NULL) && (InputData != NULL))
    {
        Init();  // create intermediate representation
    }
}


/*--------------*
 *  destructor  *
 *--------------*/

DcmToYBRImage::~DcmToYBRImage()
{
}


/*********************************************************************/


void DcmToYBRImage::Init()
{
    /* number of pixels per plane */
    const unsigned long planeSize = OFstatic_cast(unsigned long, Columns) * OFstatic_cast(unsigned long, Rows);
    switch (InputData->getRepresentation())
    {
        case EPR_Uint8:
            InterData = new DcmToYBRPixelTemplate<Uint8, Uint8>(Document, InputData, ImageStatus, planeSize, BitsPerSample);
            break;
        case EPR_Sint8:
            InterData = new DcmToYBRPixelTemplate<Sint8, Uint8>(Document, InputData, ImageStatus, planeSize, BitsPerSample);
            break;
        case EPR_Uint16:
            InterData = new DcmToYBRPixelTemplate<Uint16, Uint16>(Document, InputData, ImageStatus, planeSize, BitsPerSample);
            break;
        case EPR_Sint16:
            InterData = new DcmToYBRPixelTemplate<Sint16, Uint16>(Document, InputData, ImageStatus, planeSize, BitsPerSample);
            break;
        case EPR_Uint32:
            InterData = new DcmToYBRPixelTemplate<Uint32, Uint32>(Document, InputData, ImageStatus, planeSize, BitsPerSample);
            break;
        case EPR_Sint32:
            InterData = new DcmToYBRPixelTemplate<Sint32, Uint32>(Document, InputData, ImageStatus, planeSize, BitsPerSample);
            break;
    }
    deleteInputData();
    checkInterData();
}

/*********************************************************************/

int DcmToYBRImage::processNextFrames(const unsigned long fcount)
{
    if (DiImage::processNextFrames(fcount))
    {
        delete InterData;
        InterData = NULL;
        Init();
        return (ImageStatus == EIS_Normal);
    }
    return 0;
}
