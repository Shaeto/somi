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

#include <dcmtk/dcmimgle/dcmimage.h>
#include <dcmtk/dcmimage/dipipng.h>
#include <somi/error.h>
#include <somi/representation/error.h>
#include <somi/representation/pngwriter.h>
#include <dcmtk/ofstd/ofcond.h>
#include <iosfwd>

namespace somi
{
namespace repr
{

OFCondition DicomPngWriter::image(DicomImage& di, std::ostream& output)
{
    /* initialize PNG plugin */
    DiPNGPlugin plugin;

    plugin.setInterlaceType(E_pngInterlaceNone);
    plugin.setMetainfoType(E_pngNoMetainfo);
    plugin.setBitsPerSample(8);

    return di.writePluginFormat(&plugin, output, 0)
        ? EC_Normal
        : makeOFCondition(OFM_somirepr, ERepresentationCond_FailedRenderImage, OF_error, "failed to render image as png");
}

}
}