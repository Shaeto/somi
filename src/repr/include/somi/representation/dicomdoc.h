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

#ifndef NSSOMI_REPR_DICOMDOC_H
#define NSSOMI_REPR_DICOMDOC_H

#include <somi/representation/document.h>
#include <somi/representation/view.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <somi/representation/base.h>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class DcmFileFormat;

/*
 application/dicom
*/

namespace somi
{
namespace repr
{
class DicomDocumentView;
enum class DocumentType;

class DicomDocumentParameters
{
public:
    DicomDocumentParameters(DocumentType _doc_type) : doc_type(_doc_type), q(1.0), syntax(EXS_Unknown)
    {
    }
    DicomDocumentParameters(DocumentType _doc_type, std::string _charset)
    : doc_type(_doc_type)
    , q(1.0)
    , charset(_charset)
    , syntax(EXS_Unknown)
    {
    }
    DicomDocumentParameters(DocumentType _doc_type, std::string _charset, E_TransferSyntax _syntax, float _q = 1.0)
    : doc_type(_doc_type)
    , q(_q)
    , charset(_charset)
    , syntax(_syntax)
    {
    }

    DocumentType doc_type;
    float q;
    std::string charset;
    E_TransferSyntax syntax;
};

class DicomDocument : public Document
{
public:
    DicomDocument(DcmFileFormat& source);

    virtual OFCondition prepare(const DicomDocumentParameters& params, const DicomDocumentView& view);
    virtual OFCondition prepare_best_of(const std::vector<std::pair<DicomDocumentParameters, DicomDocumentView>>& params);

    size_t parts() const override;

    std::pair<std::string, std::unique_ptr<Writer>> writer(size_t part) override;

    std::vector<std::pair<std::string, somi::repr::Parameters>> mimeTypes() const override;

protected:
    DcmFileFormat* m_source;
    std::unique_ptr<Writer> m_writer;

private:
};

}
}
#endif