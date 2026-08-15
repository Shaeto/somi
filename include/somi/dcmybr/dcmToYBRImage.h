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
    virtual int processNextFrames(const unsigned long fcount);


protected:
    /** initialize internal data structures and member variables
     */
    void Init();
};

#endif  // NSSOMI_DCMTOYBRIMAGE_H