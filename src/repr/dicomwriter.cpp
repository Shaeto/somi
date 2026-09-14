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