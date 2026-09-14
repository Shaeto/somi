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

#include <somi/representation/dicomfilewriter.h>
#include <somi/error.h>
#include <somi/representation/error.h>
#include <dcmtk/dcmdata/dcwcache.h>
#include <somi/dcmstdstrm.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/representation/dicomwriter.h>

namespace somi
{
namespace repr
{

DicomFileWriter::DicomFileWriter(DcmFileFormat& source) : DicomWriter(source)
{
}

OFCondition DicomFileWriter::write(std::ostream& output)
{
    auto dff = getDcmFileFormat();
    if (!dff)
        return EC_InvalidValue;

    OFCondition cond;
    DcmDataset* dataSet = dff->getDataset();
    if (!dataSet)
    {
        return EC_InvalidValue;
    }

    DcmXfer oxfer(m_syntax);
    if (m_syntax == EXS_Unknown)
    {
        oxfer = dataSet->getOriginalXfer();
    }

    if (!dff->canWriteXfer(oxfer.getXfer()))
    {
        // switch to original ?
        return makeOFCondition(OFM_somirepr, ERepresentationCond_FailedWriteRequiredSyntax, OF_error, "canWriteXfer FAILED");
    }

    DcmWriteCache wcache;

    SomiDcmStdOutputStream ostrm(output);
    dff->transferInit();
    cond = dff->write(ostrm, oxfer.getXfer(), EET_ExplicitLength, &wcache, EGL_recalcGL, EPD_noChange);
    dff->transferEnd();

    return cond;
}

}
}