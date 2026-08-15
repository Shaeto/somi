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

#ifndef NSSOMI_DCMFRAMES_H
#define NSSOMI_DCMFRAMES_H

#include <dcmtk/dcmdata/dcpixseq.h>
#include <somi/logfactory.h>

class DcmDataset;

class SomiFrameAccess : public SomiLogger
{
public:
    OFCondition determineStartFragment(
        Uint32 frameNo, Sint32 numberOfFrames, DcmPixelSequence* fromPixSeq, Uint32& currentItem);

    Uint32 computeNumberOfFragments(
        Sint32 numberOfFrames, Uint32 currentFrame, Uint32 startItem, bool ignoreOffsetTable, DcmPixelSequence* pixSeq);

    OFCondition getFrameData(DcmDataset* dataSet,
        void** buf,
        uint64_t& size,
        unsigned int frameNumber = 0,
        int64_t contentStart = -1,
        int64_t contentEnd = -1);

    Uint8 getFrameBitsPerSample(DcmDataset* dataSet, int frameNumber = 0);

protected:
    Uint8 scanJpeg2000DataForBitDepth(
        const Uint8* data, const Uint32 fragmentLength, int* width = NULL, int* height = NULL, int* num_components = NULL);

    Uint8 scanJpegDataForBitDepth(const Uint8* data, const Uint32 fragmentLength);

    Uint8 scanJpegLSDataForBitDepth(
        const Uint8* data, const Uint32 fragmentLength, int* width = NULL, int* height = NULL, int* num_components = NULL);

private:
};

#endif
