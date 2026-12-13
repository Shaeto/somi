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

#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcpixseq.h>
#include <dcmtk/dcmdata/dcpxitem.h>
#include <dcmtk/dcmdata/dcswap.h>
#include <somi/error.h>
#include <somi/representation/error.h>
#include <somi/representation/dicombulkdatawriter.h>
#include <somi/dataobj.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stddef.h>
#include <stdint.h>
#include <somi/representation/dicomwriter.h>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

class DcmFileFormat;

namespace somi
{
namespace repr
{

static bool isJPEGLSStartOfImage(const Uint8* fragmentData)
{
    // A valid JPEG-LS bitstream will always start with an SOI marker FFD8, followed
    // by either an SOF55 (FFF7), COM (FFFE) or APPn (FFE0-FFEF) marker.
    if ((*fragmentData++) != 0xFF)
        return false;
    if ((*fragmentData++) != 0xD8)
        return false;
    if ((*fragmentData++) != 0xFF)
        return false;
    if ((*fragmentData == 0xF7) || (*fragmentData == 0xFE) || ((*fragmentData & 0xF0) == 0xE0))
    {
        return true;
    }
    return false;
}

static bool isJPEGStartOfImage(const Uint8* fragmentData)
{
    // A valid JPEG bitstream will always start with an SOI marker FFD8
    if ((*fragmentData++) != 0xFF)
        return false;
    if ((*fragmentData++) != 0xD8)
        return false;
    if ((*fragmentData++) != 0xFF)
        return false;
    // TODO: enhance jped stream detection

    return true;
}

static bool isJP2StartOfImage(const Uint8* fragmentData)
{
    if ((*fragmentData++) != 0xFF)
        return false;
    if ((*fragmentData++) != 0x4F)
        return false;
    if ((*fragmentData++) != 0xFF)
        return false;
    // TODO: enhance jp2 stream detection

    return true;
}

static bool isJPXStartOfImage(const Uint8* fragmentData)
{
    if ((*fragmentData++) != 0x00)
        return false;
    if ((*fragmentData++) != 0x00)
        return false;
    if ((*fragmentData++) != 0x00)
        return false;
    if ((*fragmentData++) != 0x0c)
        return false;
    if ((*fragmentData++) != 0x6a)
        return false;
    if ((*fragmentData++) != 0x50)
        return false;
    if ((*fragmentData++) != 0x20)
        return false;
    if ((*fragmentData++) != 0x20)
        return false;
    if ((*fragmentData++) != 0x0d)
        return false;
    if ((*fragmentData++) != 0x0a)
        return false;
    if ((*fragmentData++) != 0x87)
        return false;
    if ((*fragmentData++) != 0x0a)
        return false;

    return true;
}

// clone of DcmCodec::determineStartFragment method
static OFCondition determineStartFragment(
    Uint32 frameNo, Sint32 numberOfFrames, DcmPixelSequence* fromPixSeq, Uint32& currentItem)
{
    Uint32 numberOfFragments = OFstatic_cast(Uint32, fromPixSeq->card());
    if (numberOfFrames < 1 || numberOfFragments <= OFstatic_cast(Uint32, numberOfFrames)
        || frameNo >= OFstatic_cast(Uint32, numberOfFrames))
        return EC_IllegalCall;

    if (frameNo == 0)
    {
        // simple case: first frame is always at second fragment
        currentItem = 1;
        return EC_Normal;
    }

    if (numberOfFragments == OFstatic_cast(Uint32, numberOfFrames) + 1)
    {
        // standard case: there is one fragment per frame.
        currentItem = frameNo + 1;
        return EC_Normal;
    }

    // non-standard case: multiple fragments per frame.
    // We now try to consult the offset table.
    DcmPixelItem* pixItem = NULL;

    // get first pixel item, i.e. the fragment containing the offset table
    OFCondition result = fromPixSeq->getItem(pixItem, 0);
    if (result.good())
    {
        Uint8* rawOffsetTable = NULL;
        Uint32 tableLength = pixItem->getLength();
        result = pixItem->getUint8Array(rawOffsetTable);
        if (result.good())
        {
            // check if the offset table has the right size: 4 bytes for each frame (not fragment!)
            if (tableLength != 4 * OFstatic_cast(Uint32, numberOfFrames))
                return EC_IllegalCall;

            // byte swap offset table into local byte order. In file, the offset table is always in little endian
            swapIfNecessary(gLocalByteOrder, EBO_LittleEndian, rawOffsetTable, tableLength, sizeof(Uint32));

            // cast offset table to Uint32.
            const Uint32* offsetTable = OFreinterpret_cast(Uint32*, rawOffsetTable);

            // now access offset of the frame we're looking for
            Uint32 offset = offsetTable[frameNo];

            // OK, now let's look if we can find a fragment that actually corresponds to that offset.
            // In counter we compute the offset for each frame by adding all fragment lenghts
            Uint32 counter = 0;
            // now iterate over all fragments except the index table. The start of the first fragment
            // is defined as zero.
            for (Uint32 idx = 1; idx < numberOfFragments; ++idx)
            {
                if (counter == offset)
                {
                    // hooray, we are lucky. We have found the fragment we're looking for
                    currentItem = idx;
                    return EC_Normal;
                }

                // access pixel item in order to determine its length
                result = fromPixSeq->getItem(pixItem, idx);
                if (result.bad())
                    return result;

                // add pixel item length plus 8 bytes overhead for the item tag and length field
                counter += pixItem->getLength() + 8;
            }

            // bad luck. We have not found a fragment corresponding to the offset in the offset table.
            // Either we cannot correctly add numbers, or they cannot :-)
            return EC_TagNotFound;
        }
    }
    return result;
}

// clone of DJLSDecoderBase::computeNumberOfFragments method
static unsigned int computeNumberOfFragments(
    int numberOfFrames, unsigned int currentFrame, unsigned int startItem, bool ignoreOffsetTable, DcmPixelSequence* pixSeq)
{
    unsigned int numItems = static_cast<unsigned int>(pixSeq->card());
    DcmPixelItem* pixItem = NULL;

    // We first check the simple cases, that is, a single-frame image,
    // the last frame of a multi-frame image and the standard case where we do have
    // a single fragment per frame.
    if ((numberOfFrames <= 1) || (currentFrame + 1 == OFstatic_cast(unsigned int, numberOfFrames)))
    {
        // single-frame image or last frame. All remaining fragments belong to this frame
        return (numItems - startItem);
    }
    if (OFstatic_cast(unsigned int, numberOfFrames + 1) == numItems)
    {
        // multi-frame image with one fragment per frame
        return 1;
    }

    OFCondition result = EC_Normal;
    if (!ignoreOffsetTable)
    {
        // We do have a multi-frame image with multiple fragments per frame, and we are
        // not working on the last frame. Let's check the offset table if present.
        result = pixSeq->getItem(pixItem, 0);
        if (result.good() && pixItem)
        {
            unsigned int offsetTableLength = pixItem->getLength();
            if (offsetTableLength == (OFstatic_cast(unsigned int, numberOfFrames) * 4))
            {
                // offset table is non-empty and contains one entry per frame
                Uint8* offsetData = NULL;
                result = pixItem->getUint8Array(offsetData);
                if (result.good() && offsetData)
                {
                    // now we can access the offset table
                    const Uint32* offsetData32 = OFreinterpret_cast(Uint32*, offsetData);

                    // extract the offset for the NEXT frame. This offset is guaranteed to exist
                    // because the "last frame/single frame" case is handled above.
                    Uint32 offset = offsetData32[currentFrame + 1];

                    // convert to local endian byte order (always little endian in file)
                    swapIfNecessary(gLocalByteOrder, EBO_LittleEndian, &offset, sizeof(Uint32), sizeof(Uint32));

                    // determine index of start fragment for next frame
                    Uint32 byteCount = 0;
                    Uint32 fragmentIndex = 1;
                    while ((byteCount < offset) && (fragmentIndex < numItems))
                    {
                        pixItem = NULL;
                        result = pixSeq->getItem(pixItem, fragmentIndex++);
                        if (result.good() && pixItem)
                        {
                            byteCount += pixItem->getLength() + 8;  // add 8 bytes for item tag and length
                            if ((byteCount == offset) && (fragmentIndex > startItem))
                            {
                                // bingo, we have found the offset for the next frame
                                return fragmentIndex - startItem;
                            }
                        }
                        else
                            break; /* something went wrong, break out of while loop */
                    }              /* while */
                }
            }
        }
    }

    // So we have a multi-frame image with multiple fragments per frame and the
    // offset table is empty or wrong. Our last chance is to peek into the JPEG-LS
    // bistream and identify the start of the next frame.
    Uint32 nextItem = startItem;
    while (++nextItem < numItems)
    {
        pixItem = nullptr;
        result = pixSeq->getItem(pixItem, nextItem);
        if (result.good() && pixItem)
        {
            Uint8* fragmentData = nullptr;
            result = pixItem->getUint8Array(fragmentData);
            if (result.good() && fragmentData && (pixItem->getLength() > 3))
            {
                if (isJPEGLSStartOfImage(fragmentData) || isJPEGStartOfImage(fragmentData) || isJP2StartOfImage(fragmentData)
                    || isJPXStartOfImage(fragmentData))
                {
                    // found a JPEG-LS SOI marker. Assume that this is the start of the next frame.
                    return (nextItem - startItem);
                }
            }
            else
                break; /* something went wrong, break out of while loop */
        }
        else
            break; /* something went wrong, break out of while loop */
    }

    // We're bust. No way to determine the number of fragments per frame.
    return 0;
}

DicomBulkDataWriter::DicomBulkDataWriter(DcmFileFormat& source) : DicomWriter(source)
{
    m_current_frame = 0;
    m_num_frames = 1;
}

OFCondition DicomBulkDataWriter::bulk_uri(std::string uri)
{
    m_bulk_uri = uri;

    return EC_Normal;
}

OFCondition DicomBulkDataWriter::frame(unsigned int _frame)
{
    if (_frame >= m_num_frames)
    {
        return makeOFCondition(
            OFM_somirepr, ERepresentationCond_InvalidParam, OF_error, ("Wrong frame number " + std::to_string(_frame)).c_str());
    }

    m_current_frame = _frame;

    return EC_Normal;
}

OFCondition DicomBulkDataWriter::frames(std::vector<unsigned int>& frames) const
{
    auto dataset = getDcmDataset();
    if (dataset == nullptr)
    {
        return EC_InvalidValue;
    }

    unsigned int startFrame = 0;
    Sint32 endFrame;

    if (dataset->findAndGetSint32(DCM_NumberOfFrames, endFrame).bad())
    {
        endFrame = 1;
    }

    if (endFrame < 0 || static_cast<unsigned int>(endFrame) <= startFrame)
        return EC_InvalidValue;

    frames.clear();
    frames.reserve(static_cast<unsigned int>(endFrame) - startFrame);
    for (unsigned int i = startFrame; i < static_cast<unsigned int>(endFrame); i++)
    {
        frames.push_back(i + 1);
    }
    return EC_Normal;
}

OFCondition DicomBulkDataWriter::writeUncompressedPixelData(DcmDataset* dataset, DcmElement* el, std::ostream& output)
{
    unsigned int frameSize;

    if (el->getUncompressedFrameSize(dataset, frameSize, false).good() && frameSize > 0)
    {
        auto buffer = std::make_unique_for_overwrite<char[]>(frameSize);
        if (!buffer)
            return EC_MemoryExhausted;

        unsigned int startFragment = 0;
        std::string colorModel;

        OFCondition cond
            = el->getUncompressedFrame(dataset, m_current_frame, startFragment, buffer.get(), frameSize, colorModel);
        if (cond.bad())
        {
            return cond;
        }

        if (output.write(buffer.get(), frameSize).bad())
        {
            return makeOFCondition(OFM_somirepr,
                ERepresentationCond_FailedWriteData,
                OF_error,
                ("Failed to write pixel data (" + std::to_string(frameSize) + " bytes) frame "
                    + std::to_string(m_current_frame))
                    .c_str());
        }
    }
    else
        return makeOFCondition(OFM_somirepr, ERepresentationCond_InvalidParam, OF_error, "Failed to get frame size");

    return EC_Normal;
}

OFCondition DicomBulkDataWriter::writeOtherData([[maybe_unused]] DcmDataset* dataset, DcmElement* el, std::ostream& output)
{
    Uint32 size = el->getLength();
    if (size == 0)
        return EC_Normal;

    auto buffer = std::make_unique_for_overwrite<char[]>(size);
    if (!buffer)
        return EC_MemoryExhausted;

    OFCondition cond = el->getPartialValue(buffer.get(), 0, size);

    if (cond.bad())
    {
        return cond;
    }

    if (output.write(buffer.get(), size).bad())
    {
        return makeOFCondition(OFM_somirepr,
            ERepresentationCond_FailedWriteData,
            OF_error,
            ("Failed to write octet binary data (" + std::to_string(size) + " bytes)").c_str());
    }

    return EC_Normal;
}

OFCondition DicomBulkDataWriter::writeCompressedPixelData(DcmDataset* dataset, DcmElement* el, std::ostream& output)
{
    OFCondition cond;

    E_TransferSyntax syntax = dataset->getCurrentXfer();

    DcmPixelSequence* fromPixSeq = nullptr;

    DcmPixelData* pixelData = OFstatic_cast(DcmPixelData*, el);

    std::unique_ptr<DcmRepresentationParameter> rp(getDcmRepresentationParameter(syntax));

    cond = pixelData->getEncapsulatedRepresentation(syntax, rp.get(), fromPixSeq);
    if (cond.bad())
    {
        std::string tmpstr = std::string("getEncapsulatedRepresentation FAILED: ") + cond.text();
        return makeOFCondition(OFM_somirepr, ERepresentationCond_FailedGetPixelData, OF_error, tmpstr.c_str());
    }

    if (fromPixSeq == nullptr)
        return EC_MemoryExhausted;

    Uint32 currentItem = 0;

    Sint32 imageFrames = 0;

    dataset->findAndGetSint32(DCM_NumberOfFrames, imageFrames);

    if (imageFrames >= OFstatic_cast(Sint32, fromPixSeq->card()))
    {
        imageFrames = static_cast<Sint32>(fromPixSeq->card()) - 1;  // limit number of frames to number of pixel items - 1
    }

    if (imageFrames < 1)
    {
        imageFrames = 1;  // default in case the number of frames attribute is absent or contains garbage
    }

    OFCondition result = determineStartFragment(m_current_frame, imageFrames, fromPixSeq, currentItem);

    if (result.bad())
        return result;

    unsigned int numFragments = 1;

    // skip calculation for RLE
    if (syntax != EXS_RLELossless)
    {
        numFragments = computeNumberOfFragments(imageFrames, m_current_frame, currentItem, false, fromPixSeq);

        if (numFragments == 0)
        {
            return makeOFCondition(OFM_somirepr,
                ERepresentationCond_InvalidParam,
                OF_error,
                ("Failed to calculate number of framegments for frame " + std::to_string(m_current_frame)).c_str());
        }
    }

    Uint32 ci = currentItem;
    unsigned int nf = numFragments;
    DcmPixelItem* pixItem = nullptr;

    // check if all fragments are available
    while (nf)
    {
        if (fromPixSeq->getItem(pixItem, ci).bad())
        {
            return makeOFCondition(OFM_somirepr,
                ERepresentationCond_FailedGetFrameFragment,
                OF_error,
                ("Failed to access data fragment " + std::to_string(ci) + " for frame " + std::to_string(m_current_frame))
                    .c_str());
        }
        nf--;
        ci++;
    }

    ci = currentItem;
    nf = numFragments;

    Uint8* pxlData = nullptr;
    Uint32 fragmentLength = 0;

    int64_t data_pos = 0;

    while (nf)
    {
        if (fromPixSeq->getItem(pixItem, ci).bad())
        {
            return makeOFCondition(OFM_somirepr,
                ERepresentationCond_FailedGetFrameFragment,
                OF_error,
                ("Failed to access data fragment " + std::to_string(ci) + " for frame " + std::to_string(m_current_frame)
                    + " position " + std::to_string(data_pos))
                    .c_str());
        }
        fragmentLength = pixItem->getLength();
        int64_t amount = fragmentLength;

        if (pixItem->getUint8Array(pxlData).bad())
        {
            return makeOFCondition(OFM_somirepr,
                ERepresentationCond_FailedGetFrameFragment,
                OF_error,
                ("Failed to access data fragment " + std::to_string(ci) + " for frame " + std::to_string(m_current_frame))
                    .c_str());
        }

        if (amount > 0)
        {
            if (output.write(reinterpret_cast<const char*>(pxlData), amount).bad())
            {
                return makeOFCondition(OFM_somirepr,
                    ERepresentationCond_FailedWriteData,
                    OF_error,
                    ("Failed to output data fragment " + std::to_string(ci) + " for frame " + std::to_string(m_current_frame))
                        .c_str());
            }
        }
        data_pos += fragmentLength;
        nf--;
        ci++;
    }

    return EC_Normal;
}

OFCondition DicomBulkDataWriter::prepare(E_TransferSyntax syntax)
{
    OFCondition cond = DicomWriter::prepare(syntax);

    if (cond.bad())
        return cond;

    auto dataset = getDcmDataset();
    if (dataset == nullptr)
    {
        return EC_InvalidValue;
    }

    Sint32 endFrame = 1;
    if (dataset->findAndGetSint32(DCM_NumberOfFrames, endFrame).bad() || endFrame < 0)
    {
        endFrame = 1;
    }

    m_num_frames = static_cast<unsigned int>(endFrame);

    return cond;
}

OFCondition DicomBulkDataWriter::write(std::ostream& output)
{
    auto dataset = getDcmDataset();
    if (dataset == nullptr)
    {
        return EC_InvalidValue;
    }

    std::string path = m_bulk_uri;
    if (path.empty())
    {
        // default path is pixel data
        path = DCM_PixelData.toString();
    }

    somi::data::object mo(dataset);
    std::unique_ptr<somi::data::element> e(mo.getElement(path));

    if (!e || !e->getElement())
    {
        return makeOFCondition(
            OFM_somirepr, ERepresentationCond_InvalidBulkPath, OF_error, ("Failed to get field " + path).c_str());
    }

    if (!dataset->canWriteXfer(dataset->getCurrentXfer()))
    {
        // switch to original ?
        return makeOFCondition(OFM_somirepr, ERepresentationCond_FailedWriteRequiredSyntax, OF_error, "canWriteXfer FAILED");
    }

    // get result
    DcmElement* elem = e->getElement();

    if (elem->ident() == EVR_PixelData)
    {
        if (DcmXfer(dataset->getCurrentXfer()).isPixelDataCompressed())
        {
            return writeCompressedPixelData(dataset, elem, output);
        }
        else
        {
            return writeUncompressedPixelData(dataset, elem, output);
        }
    }

    return writeOtherData(dataset, elem, output);
}

}
}