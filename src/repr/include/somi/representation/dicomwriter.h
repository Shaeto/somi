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