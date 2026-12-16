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

#ifndef NSSOMI_DCMTOYBRIMAGE_H
#define NSSOMI_DCMTOYBRIMAGE_H

#include <dcmtk/config/osconfig.h>

#include <dcmtk/dcmimage/dicoimg.h>


/*---------------------*
 *  class declaration  *
 *---------------------*/

/** Class for YCbCr images
 */
class DcmToYBRImage : public DiColorImage
{
public:
    /** constructor
     *
     ** @param  docu    pointer to dataset (encapsulated)
     *  @param  status  current image status
     */
    DcmToYBRImage(const DiDocument* docu);

    /** destructor
     */
    virtual ~DcmToYBRImage();

    /** process next couple of frames
     *
     ** @param  fcount  number of frames to be processed (0 = same number as before)
     *
     ** @return status, true if successful, false otherwise
     */
    int processNextFrames(const unsigned long fcount) override;


protected:
    /** initialize internal data structures and member variables
     */
    void Init();
};

#endif  // NSSOMI_DCMTOYBRIMAGE_H