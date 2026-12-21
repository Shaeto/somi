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

#ifndef NSSOMI_REPR_IMAGE_H
#define NSSOMI_REPR_IMAGE_H

#include <somi/representation/base.h>
#include <dcmtk/dcmdata/dcfilefo.h>

class DicomImage;

namespace somi
{
namespace repr
{

class DicomImageWriter : public Writer
{
public:
    DicomImageWriter(DcmFileFormat& source);

    DicomImageWriter(const DicomImageWriter& that) = default;

    OFCondition write(std::ostream& output) override;

    void set_frame(unsigned int frame);
    void set_frames(std::vector<unsigned int> frames);
    void set_window(double window_center, double window_width);
    void set_viewport(unsigned long vw, unsigned long vh);
    void set_viewport(unsigned long vw, unsigned long vh, unsigned long sx, unsigned long sy, long sw, long sh);

protected:
    virtual OFCondition image(DicomImage& di, std::ostream& output) = 0;

private:
    DcmFileFormat* m_source;
    std::vector<unsigned int> m_frames;
    bool m_has_viewport;
    unsigned long m_vw, m_vh;
    bool m_has_scale;
    unsigned long m_sx, m_sy;
    long m_sw, m_sh;
    bool m_has_window;
    double m_window_center, m_window_width;
};

}
}
#endif