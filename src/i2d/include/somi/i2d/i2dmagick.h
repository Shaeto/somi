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

#ifndef I2DMAGICK_H
#define I2DMAGICK_H

#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/libi2d/i2dimgs.h>

/** This is a I2DImgSource implementation that can parse ImageMagick files and convert
 *  them into DICOM images.
 */
class DCMTK_DECL_EXPORT I2DMagickSource : public I2DImgSource
{
public:
    /** Constructor, initializes member variables
     *  @return none
     */
    I2DMagickSource();

    /** Returns format of input image. For this class "ImageMagick" is returned.
     *  @return Returns format of input image, i.e. "ImageMagick".
     */
    std::string inputFormat() const override;

    /** Extracts the raw BMP pixel data stream from a BMP file and returns some
     *  further information about this pixel data. Raw means that any header
     *  information is removed from the BMP stream.
     *  This function allocates memory for the pixel data returned to the user.
     *  The caller of this function is responsible for deleting the memory buffer.
     *  @param rows - [out] Rows of image
     *  @param cols - [out] Columns of image
     *  @param samplesPerPixel - [out] Number of components per pixel
     *  @param photoMetrInt - [out] The DICOM color model used for the compressed data
     *  @param bitsAlloc - [out] Bits Allocated for one sample
     *  @param bitsStored - [out] Bits Stored, Number of bits actually stored within
     *                            Bits Allocated
     *  @param highBit - [out] High Bit, Highest stored in bit within Bits Allocated
     *  @param pixelRepr - [out] Pixel Representation (0=unsigned, 1=signed)
     *  @param planConf - [out] Planar Configuration
     *  @param pixAspectH - [out] Horizontal value of pixel aspect ratio
     *  @param pixAspectV - [out] Vertical value of pixel aspect ratio
     *  @param pixData - [out] Pointer to the pixel data in BMP Interchange Format
     *  @param length - [out] Length of pixel data
     *  @param ts - [out] The transfer syntax imposed by the imported pixel pixel data
     *  @return EC_Normal, if successful, error otherwise
     */
    OFCondition readPixelData(Uint16& rows,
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
        E_TransferSyntax& ts) override;

    /** After reading of pixel data, this function can be used for getting
     *  information about lossy compression parameters.
     *  @param srcEncodingLossy - [out] Always returns false (i.e. lossless)
     *  @param srcLossyComprMethod - [out] Unused parameter
     *  @return EC_Normal if information is available, error otherwise
     */
    virtual OFCondition getLossyComprInfo(bool& srcEncodingLossy, std::string& /* srcLossyComprMethod */) const override
    {
        srcEncodingLossy = false;
        return EC_Normal;
    }

    /** Destructor, frees some memory.
     *  @return none
     */
    virtual ~I2DMagickSource();
};

#endif  // I2DMAGICK_H