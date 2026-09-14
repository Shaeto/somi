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

#include <dcmtk/dcmimgle/dcmimage.h>
#include <dcmtk/dcmjpeg/dipijpeg.h>
#include <somi/error.h>
#include <somi/representation/error.h>
#include <somi/representation/jpegwriter.h>
#include <dcmtk/dcmjpeg/djutils.h>
#include <dcmtk/ofstd/ofcond.h>
#include <iosfwd>

namespace somi
{
namespace repr
{

OFCondition DicomJpegWriter::image(DicomImage& di, std::ostream& output)
{
    unsigned int opt_quality = 90;        /* default: 90% JPEG quality */
    E_SubSampling opt_sampling = ESS_422; /* default: 4:2:2 sub-sampling */

    /* initialize JPEG plugin */
    DiJPEGPlugin plugin;
    plugin.setQuality(opt_quality);
    plugin.setSampling(opt_sampling);

    return di.writePluginFormat(&plugin, output, 0 /*opt_frame*/)
        ? EC_Normal
        : makeOFCondition(OFM_somirepr, ERepresentationCond_FailedRenderImage, OF_error, "failed to render image as jpeg");
}

}
}