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

#ifndef NSSOMI_I2D_HLSX_FILE_H
#define NSSOMI_I2D_HLSX_FILE_H

#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/dctk.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <stddef.h>
#include <sys/types.h>
#include <array>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

class DcmDataset;

namespace somi
{

namespace i2d
{

// register HOLOGIC, Inc. private tags
void registerHologicPrivateTags();

// access imaging data in Hologic dicom private tags
class HLSXFile
{
public:
    HLSXFile();

    bool fopen(const char* filename);

    int fclose();

    int fseek(off_t off, int whence);

    size_t fread(void* ptr, size_t size, size_t n);

    offile_off_t ftell() const;

    int fgetc();

    unsigned int frames_count() const
    {
        return m_ft.size();
    }

    unsigned int current_frame() const
    {
        return m_current_frame;
    }

    bool current_frame(unsigned int num);

    const std::string& getSOPInstanceUID() const
    {
        return m_instanceUid;
    }

    // these paremeters are relates to the current frame
    std::array<float, 3> getImagePositionPatient() const;

    std::array<float, 2> getPixelSpacing() const;

    float getSliceThickness() const;

protected:
    /// size of virtual buffer
    size_t va_size() const;

    /// read from virtual buffer
    size_t read(size_t pos, size_t size, unsigned char* dest) const;

private:
    /// hologic dicom file
    DcmFileFormat m_ff;
    /// list of imaging data memory buffers
    std::vector<std::pair<unsigned char*, size_t>> m_va;

    struct _HLSXFrame
    {
        _HLSXFrame(off_t offset,
            size_t size,
            std::array<float, 3> ImagePositionPatient,
            std::array<float, 2> PixelSpacing,
            float SliceThickness)
        : frame_offset(offset)
        , frame_size(size)
        , _ImagePositionPatient(ImagePositionPatient)
        , _PixelSpacing(PixelSpacing)
        , _SliceThickness(SliceThickness)
        {
        }

        size_t size() const
        {
            return frame_head.size() + frame_size + frame_tail.size();
        }

        std::vector<unsigned char> frame_head;
        off_t frame_offset;
        size_t frame_size;
        std::vector<unsigned char> frame_tail;

        std::array<float, 3> _ImagePositionPatient;
        std::array<float, 2> _PixelSpacing;
        float _SliceThickness;
    };
    /**
     * Load pixel size and slice thickness from the XML data for HLXP type.
     * @param dset source dataset
     * @param xPixelSize x pixel size (width), mm
     * @param yPixelSize y pixel size (height), mm
     * @param sliceThickness slice thickness, mm
     * @return EC_Normal if successful, an error code otherwise
     */
    OFCondition loadPixelSizeAndSliceThicknessFromXMLMetadata(
        DcmDataset* dset, float& xPixelSize, float& yPixelSize, float& sliceThickness);
    /// frames table
    std::vector<_HLSXFrame> m_ft;
    /// current frame number
    unsigned int m_current_frame;
    /// current position in the frame data
    off_t m_current_off;

    /// temporary workaround, original sop instance uid
    std::string m_instanceUid;
};

}
}
#endif