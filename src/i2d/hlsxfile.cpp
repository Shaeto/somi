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

#include <somi/i2d/hlsxfile.h>
#include <somi/i2d/hlsx.h>
#include <somi/xmlRead.h>
#include <dcmtk/dcmdata/libi2d/i2doutpl.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcdicent.h>
#include <dcmtk/dcmdata/dcdict.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dcsequen.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdint.h>
#include <stdio.h>
#include <numeric>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <stdexcept>

namespace somi
{

namespace i2d
{

// cppcheck-suppress-begin unusedStructMember
struct HLXSHeader
{
    char reserved1[6];
    char version[8];
    uint16_t reserved2;
    char type[4];  // HLXP or HLXS
    uint16_t num_frames;
    uint16_t reserved3;
    uint32_t columns;
    uint32_t rows;
    uint32_t bits_stored;
    uint32_t near_lossless;
};
// cppcheck-suppress-end unusedStructMember

struct HLSXFrameInfo
{
    float ImagePositionPatientX;
    float f1;
    float ImagePositionPatientY;
    float ImagePositionPatientZ;
    float SliceThickness;
    float z;
};

/*
Copied from comp.protocols.dicom:

I also found, that starting at data[40], you have a repetitive structure of 24 bytes (one for each frame). This structure
contains:

- pixel spacing (square pixel) (0028,0030) at the first 4 bytes of the structure, encoded as little-endian 32 bit float
- slice location (0020,1041) at position 9 to 12 of the structure, encoded as little-endian 32 bit float
*/

static bool isLittleEndian()
{
    short int number = 0x1;
    const char* numPtr = reinterpret_cast<char*>(&number);
    return (numPtr[0] == 1);
}

static uint16_t FromLE(uint16_t n)
{
    if (!isLittleEndian())
    {
        return static_cast<uint16_t>((n << 8) & 0xFFFF) | (n >> 8);
    }
    return n;
}

HLSXFile::HLSXFile() : m_current_frame(0), m_current_off(0)
{
}

bool HLSXFile::fopen(const char* filename)
{
    fclose();

    OFCondition cond = m_ff.loadFile(filename);

    if (cond.bad())
        return false;

    DcmDataset* dset = m_ff.getDataset();

    if (!dset)
    {
        fclose();
        return false;
    }

    // DCM_HOLOGIC_SCO_SoftwareVersion == "GITTv1.0"
    // DCM_HOLOGIC_SCO_ImagingDataType == "HLXS"

    DcmSequenceOfItems* ImagingSeq;

    cond = dset->findAndGetSequence(DCM_HOLOGIC_SCO_FullImageResolution, ImagingSeq);

    if (cond.good())
    {
        // HLSX is in separate sequence
        unsigned long n = ImagingSeq->card();

        for (unsigned long i = 0; i < n; i++)
        {
            DcmItem* item = ImagingSeq->getItem(i);

            if (item)
            {
                DcmElement* imagingData;

                cond = item->findAndGetElement(DCM_HOLOGIC_SCO_ImagingData, imagingData);
                if (cond.good())
                {
                    Uint8* data;

                    if (imagingData->getUint8Array(data).good())
                    {
                        m_va.push_back(std::pair<unsigned char*, size_t>(data, imagingData->getLength()));
                    }
                }
            }
        }
    }

    if (va_size() < 2048)
        return false;

    HLXSHeader header;

    if (read(0, sizeof(header), reinterpret_cast<unsigned char*>(&header)) == sizeof(header))
    {
        // ???? if (header.version != "GITT10TC" && header.type != "HLXS")

        header.num_frames = FromLE(header.num_frames);
        header.columns = FromLE(static_cast<uint16_t>(header.columns));
        header.rows = FromLE(static_cast<uint16_t>(header.rows));
        header.bits_stored = FromLE(static_cast<uint16_t>(header.bits_stored));
        header.near_lossless = FromLE(static_cast<uint16_t>(header.near_lossless));

        if (header.num_frames * 4 > 1024)
        {
            // atm we know frame table must fit 1024 bytes
            return false;
        }

        size_t frame_table_offs = va_size() - 1024;
        uint32_t frame1_offs, frame2_offs;

        if (!read(frame_table_offs, 4, reinterpret_cast<unsigned char*>(&frame1_offs)))
            return false;

        // extract per frame information
        std::vector<HLSXFrameInfo> frame_info;
        frame_info.resize(header.num_frames);

        if (read(sizeof(header), sizeof(HLSXFrameInfo) * header.num_frames, reinterpret_cast<unsigned char*>(frame_info.data()))
            != sizeof(HLSXFrameInfo) * header.num_frames)
        {
            return false;
        }

        // IF header.type == "HLXP" (not "HLXS"):
        // HLSXFrameInfo::ImagePositionPatientZ and following fields contain garbage (checked with real data)
        // Looks like HLSXFrameInfo::ImagePositionPatientX is a pixel spacing        (must be checked with more data!)
        // and only HLSXFrameInfo::ImagePositionPatientY is a slice location         (checked with real data)
        // @see https://groups.google.com/g/comp.protocols.dicom/c/aMrgjrMtyVc/m/S_h1H6JB9RoJ
        bool isHLXP = strncmp(header.type, "HLXP", sizeof(header.type)) == 0;
        float sliceThickness;  // possible slice thickness values are 1.0 and 6.0 (for modern AI-powered devices) mm
        float xPixelSize, yPixelSize;
        if (isHLXP)
        {
            // load pixel size and slice thickness from XML metadata
            DCMDATA_LIBI2D_WARN("HLXFile: Load pixel size and slice thickness from XML metadata");
            cond = loadPixelSizeAndSliceThicknessFromXMLMetadata(dset, xPixelSize, yPixelSize, sliceThickness);
            if (cond.bad())
            {
                DCMDATA_LIBI2D_WARN(cond.text());

                xPixelSize = yPixelSize = 0.087487f;
                DCMDATA_LIBI2D_WARN("HLXFile: Use default values for pixel size " << xPixelSize << " mm");

                // calculate slice thickness based on the distance between the last and the first slices
                float avgSliceThickness
                    = fabsf(frame_info[frame_info.size() - 1].ImagePositionPatientY - frame_info[0].ImagePositionPatientY)
                    / static_cast<float>(frame_info.size());
                if (fabsf(1.0f - avgSliceThickness) < 0.05f)
                {
                    // average slice thickness is about 1.0 mm
                    sliceThickness = 1.0f;
                }
                else if (fabsf(6.0f - avgSliceThickness) < 0.05f)
                {
                    // average slice thickness is about 6.0 mm
                    sliceThickness = 6.0f;
                }
                else
                {
                    // unknown slice thickness
                    DCMDATA_LIBI2D_WARN("HLXFile: Can't calculate slice thickness, use 1.0 mm");
                    sliceThickness = 1.0f;
                }
            }
        }

        for (unsigned int frame = 1; frame <= header.num_frames; frame++)
        {
            if (read(frame_table_offs + frame * 4, 4, reinterpret_cast<unsigned char*>(&frame2_offs)) != 4)
            {
                return false;
            }

            if (isHLXP)
            {
                m_ft.emplace_back(frame1_offs,
                    frame2_offs - frame1_offs,
                    std::array<float, 3>{
                        frame_info[frame - 1].ImagePositionPatientX, frame_info[frame - 1].ImagePositionPatientY, 0 },
                    std::array<float, 2>{ xPixelSize, yPixelSize },
                    sliceThickness);
            }
            else  // type==HLXS, hardcoded pixel size
            {
                m_ft.emplace_back(frame1_offs,
                    frame2_offs - frame1_offs,
                    std::array<float, 3>{ frame_info[frame - 1].ImagePositionPatientX,
                        frame_info[frame - 1].ImagePositionPatientY,
                        frame_info[frame - 1].ImagePositionPatientZ },
                    std::array<float, 2>{ 0.087487f, 0.087487f },
                    frame_info[frame - 1].SliceThickness);
            }

            std::vector<unsigned char> head, tail;

            // Create the JPEG-LS header
            // Start of image (SOI) marker
            head.insert(head.end(), { 0xFF, 0xD8 });
            // Start of JPEG-LS frame (SOF55) marker – marker segment follows
            head.insert(head.end(), { 0xFF, 0xF7 });
            // Length of marker segment = 11 bytes including the length field
            head.insert(head.end(), { 0x00, 0x0B });
            // P = Precision
            head.insert(head.end(), static_cast<unsigned char>((header.bits_stored % 256) & 0xFF));
            // Y = Number of lines (big endian)
            head.insert(
                head.end(), { static_cast<unsigned char>(header.rows / 256), static_cast<unsigned char>(header.rows % 256) });
            // X = Number of columns (big endian)
            head.insert(head.end(),
                { static_cast<unsigned char>(header.columns / 256), static_cast<unsigned char>(header.columns % 256) });
            // Nf = Number of components in the frame = 1
            head.insert(head.end(), 0x01);
            // C1 = Component ID = 1 (first and only component)
            head.insert(head.end(), 0x01);
            // Sub-sampling: H1 = 1, V1 = 1
            head.insert(head.end(), 0x11);
            // Tq1 = 0 (this field is always 0)
            head.insert(head.end(), 0x00);
            // Start of scan (SOS) marker
            head.insert(head.end(), { 0xFF, 0xDA });
            // Length of marker segment = 8 bytes including the length field
            head.insert(head.end(), { 0x00, 0x08 });
            // Ns = Number of components for this scan = 1
            head.insert(head.end(), 0x01);
            // Ci = Component ID = 1
            head.insert(head.end(), 0x01);
            // Tm1 = Mapping table index = 0 (no mapping table)
            head.insert(head.end(), 0x00);
            // NEAR
            head.insert(head.end(), static_cast<unsigned char>((header.near_lossless % 256) & 0xFF));
            // ILV = 0 (interleave mode = non-interleaved)
            head.insert(head.end(), 0x00);
            // Al = 0, Ah = 0 (no point transform)
            head.insert(head.end(), 0x00);

            // Close the JPEG-LS frame
            // End of image (EOI) marker
            tail.insert(tail.end(), { 0xFF, 0xD9 });

            m_ft.back().frame_head = head;
            m_ft.back().frame_tail = tail;

            frame1_offs = frame2_offs;
        }

        // validate frames bound
        size_t s = va_size();
        if (std::any_of(m_ft.cbegin(),
                m_ft.cend(),
                [s](const auto& f)
                {
                    return (f.frame_offset + f.frame_size) > s;
                }))
        {
            fclose();
            return false;
        }

        // temporary workaround to keep original instance uid
        std::string instanceUid;

        cond = dset->findAndGetOFStringArray(DCM_SOPInstanceUID, instanceUid);
        if (cond.good())
        {
            m_instanceUid = instanceUid;
        }


        return true;
    }

    return false;
}

int HLSXFile::fclose()
{
    m_ff.clear();
    m_ft.clear();
    m_va.clear();
    m_instanceUid.clear();
    m_current_frame = 0;
    m_current_off = 0;
    return 0;
}

int HLSXFile::fseek(off_t off, int whence)
{
    if (m_current_frame >= m_ft.size())
        return -1;

    size_t frame_size = m_ft[m_current_frame].size();

    off_t new_pos;

    if (whence == SEEK_SET)
    {
        new_pos = off;
    }
    else if (whence == SEEK_CUR)
    {
        new_pos = static_cast<off_t>(m_current_off) + off;
    }
    else if (whence == SEEK_END)
    {
        new_pos = static_cast<off_t>(frame_size) - off;
    }
    else
        return -1;

    if (new_pos < 0 || static_cast<size_t>(new_pos) >= frame_size)
        return -1;

    m_current_off = static_cast<size_t>(new_pos);

    return 0;
}

size_t HLSXFile::fread(void* ptr, size_t size, size_t n)
{
    if (m_current_frame >= m_ft.size())
        return 0;

    size_t frame_start = m_ft[m_current_frame].frame_offset;
    size_t frame_body_size = m_ft[m_current_frame].frame_size;
    size_t frame_head_size = m_ft[m_current_frame].frame_head.size();
    size_t frame_tail_size = m_ft[m_current_frame].frame_tail.size();

    unsigned char* uptr = reinterpret_cast<unsigned char*>(ptr);
    size_t nsize = n * size, rsize = 0;

    // copy from virtual frame header
    if (nsize && (m_current_off < frame_head_size))
    {
        if (((m_current_off) + nsize) <= frame_head_size)
        {
            std::memcpy(uptr, &m_ft[m_current_frame].frame_head[m_current_off], nsize);
            m_current_off += nsize;
            rsize += nsize;
            uptr += nsize;
            nsize = 0;
        }
        else
        {
            size_t hsize = frame_head_size - m_current_off;
            std::memcpy(uptr, &m_ft[m_current_frame].frame_head[m_current_off], hsize);
            m_current_off += hsize;
            rsize += hsize;
            uptr += hsize;
            nsize -= hsize;
        }
    }

    // copy from real frame body
    if (nsize && (m_current_off < (frame_head_size + frame_body_size)))
    {
        if ((m_current_off + nsize) <= (frame_head_size + frame_body_size))
        {
            size_t s = read(frame_start + m_current_off - frame_head_size, nsize, uptr);
            m_current_off += s;
            rsize += s;
            return rsize;
        }
        else
        {
            size_t bsize = (frame_head_size + frame_body_size) - m_current_off;
            size_t s = read(frame_start + m_current_off - frame_head_size, bsize, uptr);
            m_current_off += s;
            rsize += s;
            uptr += s;
            if (bsize != s)
                return rsize;
            nsize -= bsize;
        }
    }

    // copy from virtual frame tail
    if (nsize && (m_current_off < (frame_head_size + frame_body_size + frame_tail_size)))
    {
        size_t tsize = (frame_head_size + frame_body_size + frame_tail_size) - m_current_off;
        tsize = std::min(nsize, tsize);

        std::memcpy(uptr, &m_ft[m_current_frame].frame_tail[m_current_off - (frame_head_size + frame_body_size)], tsize);
        m_current_off += tsize;
    }

    return rsize;
}

off_t HLSXFile::ftell() const
{
    return static_cast<off_t>(m_current_off);
}

int HLSXFile::fgetc()
{
    unsigned char c;

    size_t s = fread(&c, 1, 1);

    if (s == 0)
        return EOF;

    return c;
}

size_t HLSXFile::va_size() const
{
    return std::accumulate(m_va.cbegin(),
        m_va.cend(),
        0U,
        [](auto a, const auto& b)
        {
            return a + b.second;
        });
}

size_t HLSXFile::read(size_t pos, size_t size, unsigned char* dest) const
{
    size_t data_start = 0;
    size_t bytes_required = size;

    for (const auto& i : m_va)
    {
        size_t data_size = i.second;

        if (pos >= data_start && pos < (data_start + data_size))
        {
            const unsigned char* src = i.first + (pos - data_start);

            size_t l = (data_size - (pos - data_start));

            if (bytes_required <= l)
            {
                std::memcpy(dest, src, bytes_required);
                bytes_required = 0;
                break;
            }

            std::memcpy(dest, src, l);

            pos += l;
            bytes_required -= l;
            dest += l;
        }
        data_start += data_size;
    }
    return size - bytes_required;
}

bool HLSXFile::current_frame(size_t num)
{
    if (num >= m_ft.size())
        return false;
    m_current_frame = num;
    m_current_off = 0;
    return true;
}

std::array<float, 3> HLSXFile::getImagePositionPatient() const
{
    std::array<float, 3> r = { 0, 0, 0 };

    if (m_current_frame >= m_ft.size())
        return r;

    return m_ft[m_current_frame]._ImagePositionPatient;
}

std::array<float, 2> HLSXFile::getPixelSpacing() const
{
    std::array<float, 2> r = { 0, 0 };

    if (m_current_frame >= m_ft.size())
        return r;

    return m_ft[m_current_frame]._PixelSpacing;
}

float HLSXFile::getSliceThickness() const
{
    if (m_current_frame >= m_ft.size())
        return 0.0;

    return m_ft[m_current_frame]._SliceThickness;
}

OFCondition HLSXFile::loadPixelSizeAndSliceThicknessFromXMLMetadata(
    DcmDataset* dset, float& xPixelSize, float& yPixelSize, float& sliceThickness)
{
    DcmElement* xmlDcmData;
    auto cond = dset->findAndGetElement(DCM_HOLOGIC_SCO_HLXPXmlData, xmlDcmData);
    if (cond.bad())
    {
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "Can't find HLXP XML data");
        ;
    }

    Uint8* xmlData;
    cond = xmlDcmData->getUint8Array(xmlData);
    if (cond.bad())
    {
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "Can't get HLXP XML data");
    }

    Uint32 xmlDataLen = xmlDcmData->getLength();
    XmlDocument doc(reinterpret_cast<const char*>(xmlData), xmlDataLen);
    if (!doc)
    {
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "Can't parse HLXP XML data");
    }

    XmlNode root(doc);
    if (!root || !root.isName("IP3D"))
    {
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "Can't find IP3D root element in HLXP XML data");
    }

    auto scanningParameters = root.getChildByName("ScanningParameters");
    if (!scanningParameters)
    {
        return makeOFCondition(OFM_dcmdata, 18, OF_error, "Can't find ScanningParameters element in HLXP XML data");
    }

    const std::array<std::pair<std::string, float*>, 3> params{ std::pair<std::string, float*>{ "XPixelSize", &xPixelSize },
        std::pair<std::string, float*>{ "YPixelSize", &yPixelSize },
        std::pair<std::string, float*>{ "ZPixelSize", &sliceThickness } };

    std::stringstream strError;
    for (auto param : params)
    {
        auto paramElement = scanningParameters.getChildByName(param.first.c_str());
        if (!paramElement)
        {
            strError << "Can't find " << param.first << " element in HLXP XML data" << std::endl;
            continue;
        }

        try
        {
            *param.second = static_cast<float>(std::atof(paramElement.getString().c_str()));
        }
        catch (const std::invalid_argument& e)
        {
            strError << "Can't convert " << param.first << " to float" << std::endl;
        }
    }
    const std::string error = strError.str();
    return error.empty() ? EC_Normal : makeOFCondition(OFM_dcmdata, 18, OF_error, error.c_str());
}

#define PRIVATE_CREATOR_NAME "HOLOGIC, Inc."

/** Register private tag(s) in runtime dictionary
 */
void registerHologicPrivateTags()
{
    DcmDataDictionary& dict = dcmDataDict.wrlock();

    dict.addEntry(new DcmDictEntry(DCM_HOLOGIC_SCO_SoftwareVersion.getGroup(),
        DCM_HOLOGIC_SCO_SoftwareVersion.getElement(),
        EVR_LO,
        "HOLOGIC_SCO_SoftwareVersion",
        1,
        1,
        "private",
        true,
        PRIVATE_CREATOR_NAME));
    dict.addEntry(new DcmDictEntry(DCM_HOLOGIC_SCO_ImagingDataType.getGroup(),
        DCM_HOLOGIC_SCO_ImagingDataType.getElement(),
        EVR_LO,
        "HOLOGIC_SCO_ImagingDataType",
        1,
        1,
        "private",
        true,
        PRIVATE_CREATOR_NAME));
    dict.addEntry(new DcmDictEntry(DCM_HOLOGIC_SCO_FullImageResolution.getGroup(),
        DCM_HOLOGIC_SCO_FullImageResolution.getElement(),
        EVR_SQ,
        "HOLOGIC_SCO_FullImageResolution",
        1,
        1,
        "private",
        true,
        PRIVATE_CREATOR_NAME));
    dict.addEntry(new DcmDictEntry(DCM_HOLOGIC_SCO_LowerImageResolution.getGroup(),
        DCM_HOLOGIC_SCO_LowerImageResolution.getElement(),
        EVR_SQ,
        "HOLOGIC_SCO_LowerImageResolution",
        1,
        1,
        "private",
        true,
        PRIVATE_CREATOR_NAME));
    dict.addEntry(new DcmDictEntry(DCM_HOLOGIC_SCO_ImagingData.getGroup(),
        DCM_HOLOGIC_SCO_ImagingData.getElement(),
        EVR_OB,
        "DCM_HOLOGIC_SCO_ImagingData",
        1,
        1,
        "private",
        true,
        PRIVATE_CREATOR_NAME));
    dict.addEntry(new DcmDictEntry(DCM_HOLOGIC_SCO_HLXPXmlData.getGroup(),
        DCM_HOLOGIC_SCO_HLXPXmlData.getElement(),
        EVR_OB,
        "DCM_HOLOGIC_SCO_HLXPXmlData",
        1,
        1,
        "private",
        true,
        PRIVATE_CREATOR_NAME));
    dcmDataDict.wrunlock();
}

}
}