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

#ifndef NSSOMI_DCMTOYBRPXT_H
#define NSSOMI_DCMTOYBRPXT_H

#include <dcmtk/config/osconfig.h>

#include <dcmtk/dcmimage/dicopxt.h>
#include <dcmtk/dcmimgle/diinpx.h> /* gcc 3.4 needs this */


/*---------------------*
 *  class declaration  *
 *---------------------*/

/** Template class to handle YCbCr pixel data
 */
template<class T1, class T2>
class DcmToYBRPixelTemplate : public DiColorPixelTemplate<T2>
{
public:
    /** constructor
     *
     ** @param  docu       pointer to DICOM document
     *  @param  pixel      pointer to input pixel representation
     *  @param  status     reference to status variable
     *  @param  planeSize  number of pixels in a plane
     *  @param  bits       number of bits per sample
     *  @param  rgb        flag, convert color model to RGB only if true
     */
    DcmToYBRPixelTemplate(
        const DiDocument* docu, const DiInputPixel* pixel, EI_Status& status, const unsigned long planeSize, const int bits)
    : DiColorPixelTemplate<T2>(docu, pixel, 3, status)
    {
        if ((pixel != NULL) && (this->Count > 0) && (status == EIS_Normal))
            convert(OFstatic_cast(const T1*, pixel->getData()) + pixel->getPixelStart(), planeSize, bits);
    }

    /** destructor
     */
    virtual ~DcmToYBRPixelTemplate()
    {
    }


private:
    /** convert input pixel data to intermediate representation
     *
     ** @param  pixel      pointer to input pixel data
     *  @param  planeSize  number of pixels in a plane
     *  @param  bits       number of bits per sample
     *  @param  rgb        flag, convert color model to RGB only if true
     */
    void convert(const T1* pixel, const unsigned long planeSize, const int bits)
    {
        if (this->Init(pixel))
        {
            const T1 offset = OFstatic_cast(T1, DicomImageClass::maxval(bits - 1));
            // use the number of input pixels derived from the length of the 'PixelData'
            // attribute), but not more than the size of the intermediate buffer
            const unsigned long count = (this->InputCount < this->Count) ? this->InputCount : this->Count;

            T2* y = this->Data[0];
            T2* cb = this->Data[1];
            T2* cr = this->Data[2];
            const T2 maxvalue = OFstatic_cast(T2, DicomImageClass::maxval(bits));
            DiPixelRepresentationTemplate<T1> rep;

            if (this->PlanarConfiguration)
            {
                unsigned long l;
                unsigned long i = count;
                const T1* r = pixel;
                const T1* g = r + planeSize;
                const T1* b = g + planeSize;
                while (i != 0)
                {
                    /* convert a single frame */
                    for (l = planeSize; (l != 0) && (i != 0); --l, --i)
                    {
                        convertValue(*(y++),
                            *(cb++),
                            *(cr++),
                            removeSign(*(r++), offset),
                            removeSign(*(g++), offset),
                            removeSign(*(b++), offset),
                            maxvalue);
                    }
                    /* jump to next frame start (skip 2 planes) */
                    r += 2 * planeSize;
                    g += 2 * planeSize;
                    b += 2 * planeSize;
                }
            }
            else
            {
                const T1* p = pixel;
                T2 r;
                T2 g;
                T2 b;
                unsigned long i;
                for (i = count; i != 0; --i)
                {
                    r = removeSign(*(p++), offset);
                    g = removeSign(*(p++), offset);
                    b = removeSign(*(p++), offset);
                    convertValue(*(y++), *(cb++), *(cr++), r, g, b, maxvalue);
                }
            }
        }
    }

    /** convert a single RGB to value YCbCr
     */
    inline void convertValue(T2& y, T2& cb, T2& cr, const T2 red, const T2 green, const T2 blue, const T2 maxvalue)
    {
        double dy
            = 0.229 * OFstatic_cast(double, red) + 0.587 * OFstatic_cast(double, green) + 0.114 * OFstatic_cast(double, blue);
        double dcb = 0.5 * OFstatic_cast(double, maxvalue) - 0.168736 * OFstatic_cast(double, red)
            - 0.331264 * OFstatic_cast(double, green) + 0.5 * OFstatic_cast(double, blue);
        double dcr = 0.5 * OFstatic_cast(double, maxvalue) + 0.5 * OFstatic_cast(double, red)
            - 0.418688 * OFstatic_cast(double, green) - 0.081312 * OFstatic_cast(double, blue);
        y = (dy < 0.0) ? 0 : (dy > OFstatic_cast(double, maxvalue)) ? maxvalue : OFstatic_cast(T2, dy + 0.5);
        cb = (dcb < 0.0) ? 0 : (dcb > OFstatic_cast(double, maxvalue)) ? maxvalue : OFstatic_cast(T2, dcb + 0.5);
        cr = (dcr < 0.0) ? 0 : (dcr > OFstatic_cast(double, maxvalue)) ? maxvalue : OFstatic_cast(T2, dcr + 0.5);

        /*#ifdef _DEBUG
                T2 r1, g1, b1;

                convertValueToRGB(r1, g1, b1, y, cb, cr, maxvalue);

                if ((r1 != red) || (g1 != green) || (b1 != blue))
                {
                    int a = 0;
                }
        #endif*/
    }

    /** convert a single YCbCr value to RGB
     */
    /* inline void convertValueToRGB(T2 &red, T2 &green, T2 &blue, const T2 y, const T2 cb, const T2 cr, const T2 maxvalue)
     {
         double dr = OFstatic_cast(double, y) + 1.4020 * OFstatic_cast(double, cr) - 0.7010 * OFstatic_cast(double, maxvalue);
         double dg = OFstatic_cast(double, y) - 0.3441 * OFstatic_cast(double, cb) - 0.7141 * OFstatic_cast(double, cr) + 0.5291
     * OFstatic_cast(double, maxvalue); double db = OFstatic_cast(double, y) + 1.7720 * OFstatic_cast(double, cb) - 0.8859 *
     OFstatic_cast(double, maxvalue); red   = (dr < 0.0) ? 0 : (dr > OFstatic_cast(double, maxvalue)) ? maxvalue :
     OFstatic_cast(T2, dr + 0.5); green = (dg < 0.0) ? 0 : (dg > OFstatic_cast(double, maxvalue)) ? maxvalue : OFstatic_cast(T2,
     dg + 0.5); blue  = (db < 0.0) ? 0 : (db > OFstatic_cast(double, maxvalue)) ? maxvalue : OFstatic_cast(T2, db + 0.5);
     }*/
};

#endif  // NSSOMI_DCMTOYBRPXT_H