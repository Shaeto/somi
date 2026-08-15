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

#include <somi/representation/dicomwriter.h>
#include <somi/dataobj.h>
#include <dcmtk/dcmjpls/djrparam.h>
#include <dcmtk/dcmjp2k/djrparam.h>
#include <dcmtk/dcmjpeg/djrplol.h>
#include <dcmtk/dcmjpeg/djrploss.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <memory>

namespace somi
{
namespace repr
{

DicomWriter::DicomWriter(DcmFileFormat& source) : m_source_dff(&source), m_source_mo(nullptr), m_syntax(EXS_Unknown)
{
}

DicomWriter::DicomWriter(const somi::data::object& source) : m_source_dff(nullptr), m_source_mo(&source), m_syntax(EXS_Unknown)
{
}

DcmFileFormat* DicomWriter::getDcmFileFormat() const
{
    if (m_source_dff)
        return m_source_dff;

    if (m_source_mo)
        return m_source_mo->getDff();

    return nullptr;
}

DcmDataset* DicomWriter::getDcmDataset() const
{
    if (m_source_dff)
        return m_source_dff->getDataset();

    if (m_source_mo)
    {
        auto dff = m_source_mo->getDff();
        if (dff)
            return dff->getDataset();
        return m_source_mo->getDset();
    }

    return nullptr;
}

DcmRepresentationParameter* DicomWriter::getDcmRepresentationParameter(E_TransferSyntax xfer)
{
    switch (xfer)
    {
        case EXS_JPEGLSLossless:
            return new DJLSRepresentationParameter(2, true);
        case EXS_JPEGLSLossy:
            return new DJLSRepresentationParameter(2, false);
        case EXS_JPEG2000LosslessOnly:
            return new DJ2KRepresentationParameter(1, true);
        case EXS_JPEG2000:
            return new DJ2KRepresentationParameter(5, false);
        case EXS_JPEGProcess14SV1:
        case EXS_JPEGProcess14:
            // lossless syntax
            return new DJ_RPLossless(6 /*selection value*/, 0 /*point transform*/);
        case EXS_JPEGProcess1:
        case EXS_JPEGProcess2_4:
        case EXS_JPEGProcess6_8:
        case EXS_JPEGProcess10_12:
            // lossy syntax
            return new DJ_RPLossy(90);
        default:;  // skip
    }

    return nullptr;
}

OFCondition DicomWriter::prepare(E_TransferSyntax syntax)
{
    OFCondition cond;

    auto dataSet = getDcmDataset();
    if (!dataSet)
    {
        return EC_InvalidValue;
    }

    if (syntax == EXS_Unknown)
        // any current representation is okay
        return EC_Normal;

    std::unique_ptr<DcmRepresentationParameter> rp(getDcmRepresentationParameter(syntax));

    if (dataSet->hasRepresentation(syntax, rp.get()))
    {
        // set required syntax as current
        cond = dataSet->chooseRepresentation(syntax, rp.get());
        if (cond.good())
        {
            m_syntax = syntax;
        }
        return cond;
    }

    DcmXfer reqXfer(syntax);

    if (reqXfer.isPixelDataCompressed())
    {
        // DICOM file is already compressed, converting to uncompressed transfer syntax first
        cond = dataSet->chooseRepresentation(EXS_LittleEndianExplicit, nullptr);
        if (cond.bad())
            return cond;
    }

    cond = dataSet->chooseRepresentation(syntax, rp.get());

    if (cond.good())
    {
        m_syntax = syntax;
    }

    return cond;
}

}
}