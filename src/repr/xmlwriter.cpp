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

#include <somi/representation/xmlwriter.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/representation/metadatawriter.h>
#include <iosfwd>

class DcmFileFormat;

namespace somi
{
namespace repr
{

DicomXmlWriter::DicomXmlWriter(DcmFileFormat& source) : DicomMetadataWriter(source)
{
}

OFCondition DicomXmlWriter::write(std::ostream& output)
{
    auto dset = getDcmDataset();
    if (dset == nullptr)
        return EC_IllegalCall;

    return dset->writeXML(output, DCMTypes::XF_useNativeModel | DCMTypes::XF_smallEncodeBase64);
}

}
}