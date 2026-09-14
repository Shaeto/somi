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

#ifndef NSSOMI_REPR_DICOM_H
#define NSSOMI_REPR_DICOM_H

#include <somi/dataobj.h>
#include <somi/representation/base.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>

class DcmDataset;
class DcmFileFormat;
class DcmRepresentationParameter;

namespace somi
{
namespace repr
{

class DicomWriter : public Writer
{
public:
    DicomWriter(DcmFileFormat& source);

    DicomWriter(const somi::data::object& source);

    DicomWriter(const DicomWriter& that) = default;

    virtual OFCondition prepare(E_TransferSyntax syntax = EXS_Unknown);

    DcmFileFormat* getDcmFileFormat() const;

    DcmDataset* getDcmDataset() const;

protected:
    DcmRepresentationParameter* getDcmRepresentationParameter(E_TransferSyntax xfer);

    DcmFileFormat* m_source_dff;
    const somi::data::object* m_source_mo;

    E_TransferSyntax m_syntax;

private:
};

}
}
#endif