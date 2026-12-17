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

/*
 *  Purpose: Class to extract pixel data and meta information from TIFF file
 *
 */


#include <somi/i2d/i2dmagick.h>
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/dcmdata/libi2d/i2doutpl.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>

#if IMAGEMAGICK_MAJOR_VERSION >= 7
#include <MagickCore/MagickCore.h>
#include <MagickCore/cache.h>
#include <MagickCore/constitute.h>
#include <MagickCore/exception.h>
#include <MagickCore/image.h>
#include <MagickCore/magick-type.h>
#else
#include <magick/MagickCore.h>
#include <magick/cache.h>
#include <magick/constitute.h>
#include <magick/exception.h>
#include <magick/image.h>
#include <magick/magick-type.h>
#endif

#include <stddef.h>
#include <sys/types.h>
#include <string>
#include <limits>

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

    if (image->rows > std::numeric_limits<std::remove_cvref_t<decltype(rows)>>::max())
        return EC_IllegalParameter;
    rows = static_cast<uint16_t>(image->rows);
    if (image->columns > std::numeric_limits<std::remove_cvref_t<decltype(cols)>>::max())
        return EC_IllegalParameter;
    cols = static_cast<uint16_t>(image->columns);
    samplesPerPixel = 3;

    Uint8 bytePerColor = image->depth > 8 ? 2 : 1;

    length = static_cast<uint32_t>(rows) * cols * samplesPerPixel * bytePerColor;
    DCMDATA_LIBI2D_DEBUG("I2DBmpSource: Starting to read bitmap data");
    pixData = new char[length];

    if (bytePerColor == 2)
    {
        Uint16* pixels = reinterpret_cast<Uint16*>(pixData);
        for (size_t y = 0; y < image->rows; y++)
        {
#if (MagickLibVersion >= 0x700)
            const Quantum* q = GetVirtualPixels(image, 0, static_cast<ssize_t>(y), image->columns, 1, exception);
            if (q != NULL)
            {
                for (size_t x = 0; x < image->columns; x++)
                {
                    *(pixels++) = GetPixelRed(image, q);
                    *(pixels++) = GetPixelGreen(image, q);
                    *(pixels++) = GetPixelBlue(image, q);
                    q += GetPixelChannels(image);
                }
            }
#else
            const PixelPacket* q = GetVirtualPixels(image, 0, static_cast<ssize_t>(y), image->columns, 1, exception);
            if (q != NULL)
            {
                for (size_t x = 0; x < image->columns; x++)
                {
                    *(pixels++) = q->red;
                    *(pixels++) = q->green;
                    *(pixels++) = q->blue;
                    ++q;
                }
            }
#endif
        }
        bitsAlloc = 16;
        bitsStored = 16;
        highBit = 15;
    }
    else
    {
        Uint8* pixels = reinterpret_cast<Uint8*>(pixData);
        for (size_t y = 0; y < image->rows; y++)
        {
#if (MagickLibVersion >= 0x700)
            const Quantum* q = GetVirtualPixels(image, 0, static_cast<ssize_t>(y), image->columns, 1, exception);
            if (q != NULL)
            {
                for (size_t x = 0; x < image->columns; x++)
                {
                    *(pixels++) = static_cast<uint8_t>(GetPixelRed(image, q) >> 8);
                    *(pixels++) = static_cast<uint8_t>(GetPixelGreen(image, q) >> 8);
                    *(pixels++) = static_cast<uint8_t>(GetPixelBlue(image, q) >> 8);
                    q += GetPixelChannels(image);
                }
            }
#else
            const PixelPacket* q = GetVirtualPixels(image, 0, static_cast<ssize_t>(y), image->columns, 1, exception);
            if (q != NULL)
            {
                for (size_t x = 0; x < image->columns; x++)
                {
                    *(pixels++) = static_cast<uint8_t>(q->red >> 8);
                    *(pixels++) = static_cast<uint8_t>(q->green >> 8);
                    *(pixels++) = static_cast<uint8_t>(q->blue >> 8);
                    ++q;
                }
            }
#endif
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
