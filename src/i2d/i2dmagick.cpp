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

/*
 *  Purpose: Class to extract pixel data and meta information from TIFF file
 *
 */


#include <somi/i2d/i2dmagick.h>
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/dcmdata/libi2d/i2doutpl.h>
#include <magick/MagickCore.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <magick/cache.h>
#include <magick/constitute.h>
#include <magick/exception.h>
#include <magick/image.h>
#include <magick/magick-type.h>
#include <stddef.h>
#include <sys/types.h>
#include <string>

I2DMagickSource::I2DMagickSource()
{
    DCMDATA_LIBI2D_DEBUG("I2DMagickSource: Plugin instantiated");
}


std::string I2DMagickSource::inputFormat() const
{
    return "ImageMagick";
}


OFCondition I2DMagickSource::readPixelData(Uint16& rows,
    Uint16& cols,
    Uint16& samplesPerPixel,
    std::string& photoMetrInt,
    Uint16& bitsAlloc,
    Uint16& bitsStored,
    Uint16& highBit,
    Uint16& pixelRepr,
    Uint16& planConf,
    Uint16& pixAspectH,
    Uint16& pixAspectV,
    char*& pixData,
    Uint32& length,
    E_TransferSyntax& ts)
{
    ExceptionInfo* exception = AcquireExceptionInfo();
    ImageInfo* image_info = CloneImageInfo(reinterpret_cast<ImageInfo*>(NULL));
    OFStandard::strlcpy(image_info->filename, m_imageFile.c_str(), sizeof(image_info->filename));
    Image* image = ReadImage(image_info, exception);

    if (image == NULL)
    {
        DestroyImageInfo(image_info);
        DestroyExceptionInfo(exception);

        return EC_MemoryExhausted;
    }

    rows = image->rows;
    cols = image->columns;
    samplesPerPixel = 3;

    Uint8 bytePerColor = image->depth > 8 ? 2 : 1;

    length = rows * cols * samplesPerPixel * bytePerColor;
    DCMDATA_LIBI2D_DEBUG("I2DBmpSource: Starting to read bitmap data");
    pixData = new char[length];

    if (bytePerColor == 2)
    {
        Uint16* pixels = reinterpret_cast<Uint16*>(pixData);
        for (ssize_t y = 0; y < (ssize_t) image->rows; y++)
        {
            const PixelPacket* q = GetVirtualPixels(image, 0, y, image->columns, 1, exception);
            if (q != NULL)
            {
                for (ssize_t x = 0; x < (ssize_t) image->columns; x++)
                {
                    *(pixels++) = q->red;
                    *(pixels++) = q->green;
                    *(pixels++) = q->blue;
                    ++q;
                }
            }
        }
        bitsAlloc = 16;
        bitsStored = 16;
        highBit = 15;
    }
    else
    {
        Uint8* pixels = reinterpret_cast<Uint8*>(pixData);
        for (ssize_t y = 0; y < (ssize_t) image->rows; y++)
        {
            const PixelPacket* q = GetVirtualPixels(image, 0, y, image->columns, 1, exception);
            if (q != NULL)
            {
                for (ssize_t x = 0; x < (ssize_t) image->columns; x++)
                {
                    *(pixels++) = q->red >> 8;
                    *(pixels++) = q->green >> 8;
                    *(pixels++) = q->blue >> 8;
                    ++q;
                }
            }
        }
        bitsAlloc = 8;
        bitsStored = 8;
        highBit = 7;
    }

    photoMetrInt = "RGB";
    planConf = 0; /* For each pixel we save rgb in that order */
    pixAspectH = pixAspectV = 1;
    pixelRepr = 0;  // unsigned data
    ts = EXS_LittleEndianExplicit;

    DestroyImage(image);
    DestroyImageInfo(image_info);
    DestroyExceptionInfo(exception);
    return EC_Normal;
}

// close file and free dynamically allocated memory
I2DMagickSource::~I2DMagickSource()
{
}
