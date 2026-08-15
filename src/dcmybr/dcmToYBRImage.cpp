/*
 *
 *  Copyright (C) 2014, NOVSYS
 *  All rights reserved.  See COPYRIGHT file for details.
 *
 *  Class for converting to YBR image
 *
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
