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
#include <dcmtk/dcmimgle/dcmimage.h>
#include <somi/error.h>
#include <somi/representation/error.h>
#include <somi/representation/imagewriter.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmimgle/diutils.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <iosfwd>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace somi
{
namespace repr
{

DicomImageWriter::DicomImageWriter(DcmFileFormat& source)
: m_source(&source)
, m_frames{}
, m_has_viewport{ false }
, m_vw{}
, m_vh{}
, m_has_scale{ false }
, m_sx{}
, m_sy{}
, m_sw{}
, m_sh{}
, m_has_window{ false }
, m_window_center{ 0 }
, m_window_width{ 0 }
{
    set_frame(0);
}

void DicomImageWriter::set_frame(unsigned int frame)
{
    m_frames.clear();
    m_frames.push_back(frame);
}

void DicomImageWriter::set_frames(std::vector<unsigned int> frames)
{
    m_frames = std::move(frames);
}

void DicomImageWriter::set_window(double window_center, double window_width)
{
    m_has_window = true;
    m_window_center = window_center;
    m_window_width = window_width;
}

void DicomImageWriter::set_viewport(unsigned long vw, unsigned long vh)
{
    m_has_viewport = true;
    m_vw = vw;
    m_vh = vh;
}

void DicomImageWriter::set_viewport(unsigned long vw, unsigned long vh, unsigned long sx, unsigned long sy, long sw, long sh)
{
    m_has_viewport = true;
    m_vw = vw;
    m_vh = vh;
    m_has_scale = true;
    m_sx = sx;
    m_sy = sy;
    m_sw = sw;
    m_sh = sh;
}

OFCondition DicomImageWriter::write(std::ostream& output)
{
    unsigned long opt_compatibilityMode = CIF_MayDetachPixelData;  // do not take over, | CIF_TakeOverExternalDataset;
    unsigned int opt_frame = 0;
    unsigned int opt_frameCount = 1; /* default: one frame */

    DcmDataset* dataset = m_source->getDataset();
    E_TransferSyntax xfer = dataset->getOriginalXfer();

    Sint32 frameCount;
    if (dataset->findAndGetSint32(DCM_NumberOfFrames, frameCount).bad())
    {
        frameCount = 1;
    }

    if (m_frames.empty())
    {
        return makeOFCondition(OFM_somirepr, ERepresentationCond_InvalidParam, OF_error, "Invalid frame number");
    }

    // ?
    opt_frame = m_frames[0];
    if (static_cast<int>(opt_frame) >= frameCount)
    {
        return makeOFCondition(OFM_somirepr,
            ERepresentationCond_InvalidParam,
            OF_error,
            ("Invalid frame number " + std::to_string(opt_frame) + " of " + std::to_string(frameCount)).c_str());
    }

    if ((opt_frameCount == 0) || ((opt_frame == 0) && (opt_frameCount == OFstatic_cast(Uint32, frameCount))))
    {
        // since we process all frames anyway, decompress the complete pixel data (if required)
        opt_compatibilityMode |= CIF_DecompressCompletePixelData;
    }
    if (frameCount > 1)
    {
        // use partial read access to pixel data (only in case of multiple frames)
        opt_compatibilityMode |= CIF_UsePartialAccessToPixelData;
    }

    std::unique_ptr<DicomImage> di
        = std::make_unique<DicomImage>(m_source, xfer, opt_compatibilityMode, opt_frame, opt_frameCount);
    if (di == nullptr)
    {
        return EC_MemoryExhausted;
    }

    if (di->getStatus() != EIS_Normal)
    {
        return makeOFCondition(
            OFM_somirepr, ERepresentationCond_FailedOpenImage, OF_error, DicomImage::getString(di->getStatus()));
    }

    if (m_has_window)
    {
        if (!di->setWindow(m_window_center, m_window_width))
        {
            //    OFLOG_WARN(wadoLogger, "cannot set VOI window to specified values " << opt_windowCenter << ", " <<
            //    opt_windowWidth);
        }
    }
    else
    {
        di->setWindow(0);
    }

    int flip_x = 0, flip_y = 0;
    {
        if (!m_has_viewport || m_vw == 0)
            m_vw = di->getWidth();

        if (!m_has_viewport || m_vh == 0)
            m_vh = di->getHeight();

        if (!m_has_scale)
            m_sx = 0;

        if (!m_has_scale)
            m_sy = 0;

        if (!m_has_scale || m_sw == 0)
            m_sw = static_cast<long>(di->getWidth() - m_sx);

        if (!m_has_scale || m_sh == 0)
            m_sh = static_cast<long>(di->getHeight() - m_sy);

        if (m_sw < 0)
        {
            m_sw = -m_sw;
            flip_x = 1;
        }

        if (m_sh < 0)
        {
            m_sh = -m_sh;
            flip_y = 1;
        }
    }
    // clipping
    if (m_sx || m_sy || (m_sx + static_cast<unsigned long>(m_sw)) != di->getWidth()
        || (m_sy + static_cast<unsigned long>(m_sh)) != di->getHeight())
    {
        std::unique_ptr<DicomImage> newimage(di->createClippedImage(static_cast<long>(m_sx),
            static_cast<long>(m_sy),
            static_cast<unsigned long>(m_sw),
            static_cast<unsigned long>(m_sh)));
        if (newimage == nullptr)
        {
            return makeOFCondition(OFM_somirepr, ERepresentationCond_FailedClipImage, OF_error, "failed to clip image");
        }
        di = std::move(newimage);
    }

    // scaling
    if (m_vw != di->getWidth() || m_vh != di->getHeight())
    {
        unsigned int opt_useInterpolation = 1;
        std::unique_ptr<DicomImage> newimage;
        // we want to keep aspect ratio
        if ((static_cast<double>(di->getWidth()) / static_cast<double>(m_vh))
            > (static_cast<double>(di->getHeight()) / static_cast<double>(m_vh)))
        {
            newimage.reset(di->createScaledImage(m_vw, 0, OFstatic_cast(int, opt_useInterpolation), 1));
        }
        else
        {
            newimage.reset(di->createScaledImage(0, m_vw, OFstatic_cast(int, opt_useInterpolation), 1));
        }

        if (newimage == nullptr)
        {
            return makeOFCondition(OFM_somirepr, ERepresentationCond_FailedScaleImage, OF_error, "failed to scale image to");
        }
        di = std::move(newimage);
    }

    if (di)
    {
        if (flip_x || flip_y)
        {
            di->flipImage(flip_x, flip_y);
        }
    }

    return image(*di, output);
}

}
}