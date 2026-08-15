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