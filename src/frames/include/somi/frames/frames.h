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

    unsigned int getFrameBitsPerSample(DcmDataset* dataSet, unsigned int frameNumber = 0);

protected:
    unsigned int scanJpeg2000DataForBitDepth(const Uint8* data,
        const Uint32 fragmentLength,
        unsigned int& width,
        unsigned int& height,
        unsigned int& num_components,
        bool& sgnd);

    unsigned int scanJpegDataForBitDepth(const Uint8* data, const Uint32 fragmentLength);

    unsigned int scanJpegLSDataForBitDepth(const Uint8* data,
        const Uint32 fragmentLength,
        unsigned int& width,
        unsigned int& height,
        unsigned int& num_components);

private:
};

#endif
