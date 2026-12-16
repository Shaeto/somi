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

#include <dcmtk/dcmdata/dcpixseq.h>
#include <dcmtk/dcmdata/dcpxitem.h>
#include <somi/frames/frames.h>
#include <somi/logfactory.h>
#include <dcmtk/dcmjp2k/dj2kutil.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <dcmtk/dcmdata/dcswap.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <type_traits>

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

static Uint16 readUint16(const Uint8* data)
{
    return ((static_cast<uint16_t>(*data) << 8) | static_cast<uint16_t>(*(data + 1)));
}

static Uint32 readUint32(const Uint8* data)
{
    return ((static_cast<uint32_t>(*data) << 24) | (static_cast<uint32_t>(*(data + 1)) << 16)
        | (static_cast<uint32_t>(*(data + 2)) << 8) | (static_cast<uint32_t>(*(data + 3))));
}

unsigned int SomiFrameAccess::scanJpeg2000DataForBitDepth(const Uint8* data,
    const Uint32 fragmentLength,
    unsigned int& width,
    unsigned int& height,
    unsigned int& num_components,
    bool& sgnd)
{
    Uint32 offset = 0;
    while (offset + 4 < fragmentLength)
    {
        switch (readUint16(data + offset))
        {
            case 0xff4f:  // SOC
            case 0xff93:  // SOD
            case 0xffd9:  // EOC
            case 0xff92:  // EPH
                offset += 2;
                break;
            case 0xff51:  // SIZ!
                num_components = readUint16(data + offset + 38);
                width = readUint32(data + offset + 6);
                height = readUint32(data + offset + 10);
                return (data[offset + 40] & 0x7f) + 1;
            case 0xff52:  // COD
            case 0xff53:  // COC
            case 0xff55:  // TLM
            case 0xff57:  // PLM
            case 0xff58:  // PLT
            case 0xff5c:  // QCD
            case 0xff5d:  // QCC
            case 0xff5e:  // RGN
            case 0xff5f:  // POD
            case 0xff60:  // PPM
            case 0xff61:  // PPT
            case 0xff90:  // SOT
            case 0xff91:  // SOP
            case 0xff64:  // CME
                offset += readUint16(data + offset + 2) + 2U;
                break;
            default:
                if ((data[offset] == 0xff) && (data[offset + 1] >= 0x30) && (data[offset + 1] <= 0x3f))  // RES reserved markers
                {
                    offset += 2U;
                }
                else
                {
                    return DcmJp2kHelper::guessStreamBitness(data, fragmentLength, width, height, num_components, sgnd);
                }
                break;
        }
    }          // while
    return 0;  // no SIZ marker found
}

unsigned int SomiFrameAccess::scanJpegDataForBitDepth(const Uint8* data, const Uint32 fragmentLength)
{
    // first, check whether there is any JPEG data at all
    if (data == NULL)
        return 0;
    Uint32 offset = 0;
    while (offset + 4 < fragmentLength)
    {
        switch (readUint16(data + offset))
        {
            case 0xffc0:  // SOF_0: JPEG baseline
                return data[offset + 4];
            /* break; */
            case 0xffc1:  // SOF_1: JPEG extended sequential DCT
                return data[offset + 4];
            /* break; */
            case 0xffc2:  // SOF_2: JPEG progressive DCT
                return data[offset + 4];
            /* break; */
            case 0xffc3:  // SOF_3: JPEG lossless sequential
                return data[offset + 4];
            /* break; */
            case 0xffc5:  // SOF_5: differential (hierarchical) extended sequential, Huffman
                return data[offset + 4];
            /* break; */
            case 0xffc6:  // SOF_6: differential (hierarchical) progressive, Huffman
                return data[offset + 4];
            /* break; */
            case 0xffc7:  // SOF_7: differential (hierarchical) lossless, Huffman
                return data[offset + 4];
            /* break; */
            case 0xffc8:  // Reserved for JPEG extentions
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xffc9:  // SOF_9: extended sequential, arithmetic
                return data[offset + 4];
            /* break; */
            case 0xffca:  // SOF_10: progressive, arithmetic
                return data[offset + 4];
            /* break; */
            case 0xffcb:  // SOF_11: lossless, arithmetic
                return data[offset + 4];
            /* break; */
            case 0xffcd:  // SOF_13: differential (hierarchical) extended sequential, arithmetic
                return data[offset + 4];
            /* break; */
            case 0xffce:  // SOF_14: differential (hierarchical) progressive, arithmetic
                return data[offset + 4];
            /* break; */
            case 0xffcf:  // SOF_15: differential (hierarchical) lossless, arithmetic
                return data[offset + 4];
            /* break; */
            case 0xffc4:  // DHT
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xffcc:  // DAC
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xffd0:  // RST m
            case 0xffd1:
            case 0xffd2:
            case 0xffd3:
            case 0xffd4:
            case 0xffd5:
            case 0xffd6:
            case 0xffd7:
                offset += 2;
                break;
            case 0xffd8:  // SOI
                offset += 2;
                break;
            case 0xffd9:  // EOI
                offset += 2;
                break;
            case 0xffda:  // SOS
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xffdb:  // DQT
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xffdc:  // DNL
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xffdd:  // DRI
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xffde:  // DHP
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xffdf:  // EXP
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xffe0:  // APPn
            case 0xffe1:
            case 0xffe2:
            case 0xffe3:
            case 0xffe4:
            case 0xffe5:
            case 0xffe6:
            case 0xffe7:
            case 0xffe8:
            case 0xffe9:
            case 0xffea:
            case 0xffeb:
            case 0xffec:
            case 0xffed:
            case 0xffee:
            case 0xffef:
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xfff0:  // JPGn
            case 0xfff1:
            case 0xfff2:
            case 0xfff3:
            case 0xfff4:
            case 0xfff5:
            case 0xfff6:
            case 0xfff7:
            case 0xfff8:
            case 0xfff9:
            case 0xfffa:
            case 0xfffb:
            case 0xfffc:
            case 0xfffd:
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xfffe:  // COM
                offset += readUint16(data + offset + 2) + 2U;
                break;
            case 0xffff:  // fill byte 0xff (skip one byte only)
                offset += 1U;
                break;
            case 0xff01:  // TEM
                break;
            default:
                if ((data[offset] == 0xff) && (data[offset + 1] > 2) && (data[offset + 1] <= 0xbf))  // RES reserved markers
                {
                    offset += 2U;
                }
                else
                {
                    _somiVLOG_ERR("found invalid marker in JPEG stream while scanning for bit depth: 0x%02x 0x%02x",
                        OFstatic_cast(int, data[offset]),
                        OFstatic_cast(int, data[offset + 1]));
                    return 0;  // syntax error, stop parsing
                }
                break;
        }
    }          // while
    return 0;  // no SOF marker found
}

unsigned int SomiFrameAccess::scanJpegLSDataForBitDepth(const Uint8* data,
    const Uint32 fragmentLength,
    unsigned int& width,
    unsigned int& height,
    [[maybe_unused]] unsigned int& num_components)
{
    Uint32 offset = 0;

    if (fragmentLength < 16 || (data[offset] != 0xFF && data[offset + 1] != 0xD8))
        return 0;

    offset += 2;

    while (offset < (fragmentLength - 16))
    {
        if (data[offset++] != 0xFF)
            return 0;

        Uint8 marker = data[offset++];
        Uint32 cbyteStart = offset;

        Uint16 cbyteMarker = readUint16(data + offset);
        offset += 2;

        switch (marker)
        {
            case 0xDA:
                return 0;
            case 0xF7:
                // start of frame
                height = readUint16(data + offset + 1);
                width = readUint16(data + offset + 3);
                return data[offset];
                break;
            case 0xFE:
                // commentary block
                break;
            case 0xF8:
                // preset parameters
                break;
            case 0xE0:
                // Jfif
                break;
            case 0xE7:
                // color space
                break;
            case 0xE8:
                // color x-form
                break;
            // Other tags not supported (among which DNL DRI)
            default:
                return 0;
        }

        offset = cbyteStart + cbyteMarker;
    }
    return 0;  // no SOF marker found
}

OFCondition SomiFrameAccess::determineStartFragment(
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
        Uint32 tableLength = pixItem->getLength();
        Uint8* rawOffsetTable = nullptr;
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
Uint32 SomiFrameAccess::computeNumberOfFragments(
    Sint32 numberOfFrames, Uint32 currentFrame, Uint32 startItem, bool ignoreOffsetTable, DcmPixelSequence* pixSeq)
{
    unsigned long numItems = pixSeq->card();
    DcmPixelItem* pixItem = NULL;

    // We first check the simple cases, that is, a single-frame image,
    // the last frame of a multi-frame image and the standard case where we do have
    // a single fragment per frame.
    if ((numberOfFrames <= 1) || (currentFrame + 1 == OFstatic_cast(Uint32, numberOfFrames)))
    {
        // single-frame image or last frame. All remaining fragments belong to this frame
        return static_cast<uint32_t>(numItems - startItem);
    }
    if (OFstatic_cast(Uint32, numberOfFrames + 1) == numItems)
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
            Uint32 offsetTableLength = pixItem->getLength();
            if (offsetTableLength == (OFstatic_cast(Uint32, numberOfFrames) * 4))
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
        pixItem = NULL;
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

OFCondition SomiFrameAccess::getFrameData(
    DcmDataset* dataSet, void** buf, uint64_t& size, unsigned int frameNumber, int64_t contentStart, int64_t contentEnd)
{
    OFCondition cond;

    std::string objSOPClass, objTransferSyntax;

    if (!dataSet)
        return EC_IllegalParameter;

    DcmXfer fileXfer(dataSet->getCurrentXfer());

    dataSet->findAndGetOFString(DCM_SOPClassUID, objSOPClass);
    objTransferSyntax = fileXfer.getXferID();

    DcmPixelSequence* fromPixSeq = NULL;

    DcmElement* pxel = NULL;
    if (dataSet->findAndGetElement(DCM_PixelData, pxel).bad())
    {
        _somiVLOG_ERR("Failed to access pixel data for %s, %s", objSOPClass.c_str(), objTransferSyntax.c_str());
        return EC_MemoryExhausted;
    }
    DcmPixelData* pixelData = OFstatic_cast(DcmPixelData*, pxel);

    if (!fileXfer.isPixelDataCompressed())
    {
        Uint32 frameSize = 0;
        if (pxel->getUncompressedFrameSize(dataSet, frameSize, true).bad())
            return EC_IllegalParameter;

        size_t partialDataLength = pxel->getLength();

        Sint32 imageFrames = 0;

        dataSet->findAndGetSint32(DCM_NumberOfFrames, imageFrames);

        int possibleFrames = static_cast<int>(partialDataLength / frameSize);
        if (imageFrames < 1)
            imageFrames = 1;  // default in case the number of frames attribute is absent or contains garbage
        if (imageFrames > possibleFrames)
            imageFrames = possibleFrames;  // limit number of frames to number of pixel items - 1

        if (frameNumber >= static_cast<unsigned int>(imageFrames))
        {
            _somiVLOG_ERR("Wrong frame number %u for %s, %s", frameNumber, objSOPClass.c_str(), objTransferSyntax.c_str());
            return EC_IllegalParameter;
        }

        size_t partialDataOffset = frameSize * frameNumber, partialDataSize = frameSize;

        if (contentStart >= 0 && contentEnd > contentStart)
        {
            partialDataOffset += static_cast<size_t>(contentStart);
            partialDataSize = static_cast<size_t>(contentEnd) - static_cast<size_t>(contentStart);
        }

        if (partialDataOffset > partialDataLength)
            return EC_IllegalParameter;

        if ((partialDataOffset + partialDataSize) > partialDataLength)
        {
            partialDataSize = partialDataLength - partialDataOffset;
        }

        size = partialDataSize;
        if (!buf)
            return EC_Normal;

        *buf = malloc(partialDataSize);
        if (!*buf)
            return EC_MemoryExhausted;

        if (pxel->getPartialValue(*buf, static_cast<uint32_t>(partialDataOffset), static_cast<uint32_t>(partialDataSize)).bad())
        {
            free(*buf);
            return EC_MemoryExhausted;
        }
        return EC_Normal;
    }

    if (pixelData->getEncapsulatedRepresentation(fileXfer.getXfer(), NULL, fromPixSeq).bad())
    {
        _somiVLOG_ERR("Failed to access pixel data for %s, %s", objSOPClass.c_str(), objTransferSyntax.c_str());
        return EC_MemoryExhausted;
    }

    Uint32 currentItem = 0;

    Sint32 imageFrames = 0;

    dataSet->findAndGetSint32(DCM_NumberOfFrames, imageFrames);

    if (imageFrames >= OFstatic_cast(Sint32, fromPixSeq->card()))
        imageFrames = OFstatic_cast(Sint32, fromPixSeq->card()) - 1;  // limit number of frames to number of pixel items - 1
    if (imageFrames < 1)
        imageFrames = 1;  // default in case the number of frames attribute is absent or contains garbage

    if (frameNumber >= static_cast<unsigned int>(imageFrames))
    {
        _somiVLOG_ERR("Wrong frame number %u for %s, %s", frameNumber, objSOPClass.c_str(), objTransferSyntax.c_str());
        return EC_IllegalParameter;
    }

    determineStartFragment(frameNumber, imageFrames, fromPixSeq, currentItem);

    unsigned int numFragments = 1;

    // skip calculation for RLE
    if (fileXfer.getXfer() != EXS_RLELossless)
    {
        numFragments = computeNumberOfFragments(imageFrames, frameNumber, currentItem, false, fromPixSeq);

        if (numFragments == 0)
        {
            _somiVLOG_ERR("Failed to calculate number of frame %u for %s, %s",
                frameNumber,
                objSOPClass.c_str(),
                objTransferSyntax.c_str());
            return EC_MemoryExhausted;
        }
    }

    Uint32 ci = currentItem;
    unsigned int nf = numFragments;
    DcmPixelItem* pixItem = NULL;

    unsigned int fragmentLength;
    uint64_t dataSize = 0;
    uint64_t data_pos = 0;

    // check if all fragments are available
    while (nf)
    {
        if (fromPixSeq->getItem(pixItem, ci).bad())
        {
            _somiVLOG_ERR("Failed to access fragment %u of frame %u for %s, %s",
                ci,
                frameNumber,
                objSOPClass.c_str(),
                objTransferSyntax.c_str());
            return EC_MemoryExhausted;
        }
        fragmentLength = pixItem->getLength();
        int64_t amount = fragmentLength;

        if (contentStart >= 0)
        {
            int64_t s_contentStart = static_cast<int64_t>(data_pos);
            int64_t s_contentEnd = static_cast<int64_t>(data_pos) + static_cast<int64_t>(fragmentLength) - 1;

            if (s_contentStart > contentEnd)
                break;

            if (s_contentEnd < contentStart)
            {
                amount = 0;
            }
            else
            {
                amount = s_contentEnd - s_contentStart + 1;

                if (s_contentStart < contentStart)
                {
                    amount -= contentStart - s_contentStart;
                }

                if (s_contentEnd > contentEnd)
                    amount -= s_contentEnd - contentEnd;
            }
        }

        if (amount > 0)
            dataSize += static_cast<uint64_t>(amount);
        data_pos += fragmentLength;
        nf--;
        ci++;
    }

    size = dataSize;

    // check if client is only asked to calculate data size
    if (!buf)
        return EC_Normal;

    ci = currentItem;
    nf = numFragments;

    Uint8* pxlData = NULL;

    data_pos = 0;

    _somiVLOG_DEBUG("Allocating %" PRIu64 " bytes memory pool for frame data", dataSize);

    *buf = malloc(dataSize);

    if (!*buf)
    {
        _somiVLOG_ERR("Failed to allocate %" PRIu64 " bytes", dataSize);
        return EC_MemoryExhausted;
    }

    uint64_t buf_pos = 0;

    while (nf)
    {
        if (fromPixSeq->getItem(pixItem, ci).bad())
        {
            _somiVLOG_ERR("Failed to access fragment %u of frame %u for %s, %s",
                ci,
                frameNumber,
                objSOPClass.c_str(),
                objTransferSyntax.c_str());
            free(*buf);
            *buf = NULL;
            return EC_MemoryExhausted;
        }
        fragmentLength = pixItem->getLength();
        int64_t amount = fragmentLength;

        if (pixItem->getUint8Array(pxlData).bad())
        {
            _somiVLOG_ERR("Failed to access data of fragment %u of frame %u for %s, %s",
                ci,
                frameNumber,
                objSOPClass.c_str(),
                objTransferSyntax.c_str());
            free(*buf);
            *buf = NULL;
            return EC_MemoryExhausted;
        }
        if (contentStart >= 0)
        {
            int64_t s_contentStart = static_cast<int64_t>(data_pos);
            int64_t s_contentEnd = static_cast<int64_t>(data_pos) + static_cast<int64_t>(fragmentLength) - 1;

            if (s_contentStart > contentEnd)
                break;

            if (s_contentEnd < contentStart)
            {
                amount = 0;
            }
            else
            {
                amount = s_contentEnd - s_contentStart + 1;

                if (s_contentStart < contentStart)
                {
                    amount -= contentStart - s_contentStart;
                    pxlData += contentStart - s_contentStart;
                }

                if (s_contentEnd > contentEnd)
                    amount -= s_contentEnd - contentEnd;
            }
        }

        if (amount > 0)
        {
            if ((buf_pos + static_cast<size_t>(amount)) > dataSize)
            {
                free(*buf);
                *buf = NULL;
                _somiVLOG_ERR("Failed to fit fragment %u data of frame %u for %s, %s to pre-allocated buffer of %" PRIu64
                              " bytes",
                    ci,
                    frameNumber,
                    objSOPClass.c_str(),
                    objTransferSyntax.c_str(),
                    dataSize);
                return EC_MemoryExhausted;
            }

            memcpy((reinterpret_cast<unsigned char*>(*buf)) + buf_pos, pxlData, static_cast<size_t>(amount));
            buf_pos += static_cast<size_t>(amount);
        }
        data_pos += fragmentLength;
        nf--;
        ci++;
    }

    return EC_Normal;
}

unsigned int SomiFrameAccess::getFrameBitsPerSample(DcmDataset* dataSet, unsigned int frameNumber)
{
    Uint8* data;
    uint64_t size;

    DcmXfer fileXfer(dataSet->getCurrentXfer());

    E_TransferSyntax trSyn = fileXfer.getXfer();

    switch (trSyn)
    {
        case EXS_LittleEndianExplicit:
        case EXS_BigEndianExplicit:
        case EXS_LittleEndianImplicit:
        case EXS_RLELossless:
        {
            Uint16 imageBitsStored = 0;
            if (dataSet->findAndGetUint16(DCM_BitsStored, imageBitsStored).bad())
                return 0;
            return imageBitsStored;
        }
        default:
            break;
    }

    // is 16384 enough to parse header ?
    if (getFrameData(dataSet, reinterpret_cast<void**>(&data), size, frameNumber, 0, 16384).bad())
    {
        return 0;
    }

    unsigned int bits = 0;
    unsigned int width;
    unsigned int height;
    unsigned int num_components;
    bool sgnd;

    switch (trSyn)
    {
        case EXS_JPEGLSLossless:
        case EXS_JPEGLSLossy:
            bits = scanJpegLSDataForBitDepth(data, static_cast<uint32_t>(size), width, height, num_components);
            break;
        case EXS_JPEG2000LosslessOnly:
        case EXS_JPEG2000:
        case EXS_JPEG2000MulticomponentLosslessOnly:
        case EXS_JPEG2000Multicomponent:
            bits = scanJpeg2000DataForBitDepth(data, static_cast<uint32_t>(size), width, height, num_components, sgnd);
            break;
        case EXS_JPEGProcess1:
        case EXS_JPEGProcess2_4:
        case EXS_JPEGProcess3_5:
        case EXS_JPEGProcess6_8:
        case EXS_JPEGProcess7_9:
        case EXS_JPEGProcess10_12:
        case EXS_JPEGProcess11_13:
        case EXS_JPEGProcess14:
        case EXS_JPEGProcess15:
        case EXS_JPEGProcess16_18:
        case EXS_JPEGProcess17_19:
        case EXS_JPEGProcess20_22:
        case EXS_JPEGProcess21_23:
        case EXS_JPEGProcess24_26:
        case EXS_JPEGProcess25_27:
        case EXS_JPEGProcess28:
        case EXS_JPEGProcess29:
        case EXS_JPEGProcess14SV1:
            bits = scanJpegDataForBitDepth(data, static_cast<uint32_t>(size));
            break;
        default:
            break;
    }
    free(data);

    return bits;
}
