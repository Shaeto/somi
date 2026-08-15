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
    std::string inputFormat() const;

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
        E_TransferSyntax& ts);

    /** After reading of pixel data, this function can be used for getting
     *  information about lossy compression parameters.
     *  @param srcEncodingLossy - [out] Always returns false (i.e. lossless)
     *  @param srcLossyComprMethod - [out] Unused parameter
     *  @return EC_Normal if information is available, error otherwise
     */
    virtual OFCondition getLossyComprInfo(bool& srcEncodingLossy, std::string& /* srcLossyComprMethod */) const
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