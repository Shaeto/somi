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

#include <somi/representation/dicommetadatadoc.h>
#include <somi/representation/jsonwriter.h>
#include <somi/representation/xmlwriter.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/representation/base.h>
#include <somi/representation/dicomdoc.h>
#include <somi/representation/mimes.h>
#include <somi/representation/view.h>
#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

/*
 application/dicom+json
 application/dicom+xml
*/

namespace somi
{
namespace repr
{

DicomMetadataDocument::DicomMetadataDocument(DcmFileFormat& source, ssize_t min_bulk_datasize, const std::string& bulk_base_uri)
: DicomDocument(source)
, m_min_bulk_datasize(min_bulk_datasize)
, m_bulk_base_uri(bulk_base_uri)
{
    m_doc_type = DocumentType::Unknown;
}

OFCondition DicomMetadataDocument::prepare(
    const DicomDocumentParameters& params, [[maybe_unused]] const DicomDocumentView& view)
{
    if (!m_source)
        return EC_IllegalCall;

    DcmDataset* dataSet = m_source->getDataset();
    if (!dataSet)
    {
        return EC_IllegalCall;
    }

    if (params.charset.length())
    {
        std::string source_charset;

        dataSet->findAndGetOFStringArray(DCM_SpecificCharacterSet, source_charset);

        if (source_charset.empty())
            source_charset = "ISO_IR 100";  // move to some config

        if (source_charset != params.charset)
        {
            OFCondition cond = dataSet->convertCharacterSet(params.charset, DCMTypes::CF_discardIllegal);
            if (cond.bad())
                return cond;
        }
    }
    else
    {
#if 0
        // expect that SpecificCharacterSet contains the correct value
        status = dataSet->convertToUTF8();
        if (status.bad())
        {
            return status;
        }
#endif
    }

    if (params.doc_type == DocumentType::ApplicationDicomJSON)
    {
        DicomJsonWriter* _writer = new DicomJsonWriter(*m_source, false, m_min_bulk_datasize, m_bulk_base_uri);
        m_writer.reset(_writer);

        OFCondition cond = _writer->prepare(params.syntax);
        if (cond.bad())
            return cond;
    }
    else if (params.doc_type == DocumentType::ApplicationDicomXML)
    {
        DicomXmlWriter* _writer = new DicomXmlWriter(*m_source);
        m_writer.reset(_writer);

        OFCondition cond = _writer->prepare(params.syntax);
        if (cond.bad())
            return cond;
    }
    else
        return EC_IllegalCall;

    m_doc_type = params.doc_type;

    return EC_Normal;
}

OFCondition DicomMetadataDocument::prepare_best_of(
    const std::vector<std::pair<DicomDocumentParameters, DicomDocumentView>>& params)
{
    if (!m_source)
        return EC_IllegalCall;

    DcmDataset* dataSet = m_source->getDataset();
    if (!dataSet)
    {
        return EC_IllegalCall;
    }

    std::string source_charset;
    dataSet->findAndGetOFStringArray(DCM_SpecificCharacterSet, source_charset);

    E_TransferSyntax current_syntax = dataSet->getCurrentXfer();

    std::vector<std::pair<size_t, float>> ql;
    for (size_t i = 0; i < params.size(); i++)
    {
        if (params[i].first.doc_type == DocumentType::ApplicationDicomJSON
            || params[i].first.doc_type == DocumentType::ApplicationDicomXML)
        {
            float q = 0.0f;
            if (params[i].first.syntax == EXS_Unknown || current_syntax == params[i].first.syntax)
                q += 0.5f;
            if (!params[i].first.charset.length() || params[i].first.charset == source_charset)
                q += 0.25f;
            ql.emplace_back(i, q);
        }
    }
    std::sort(ql.begin(),
        ql.end(),
        [](const auto& a, const auto& b)
        {
            return a.second > b.second;
        });

    if (!ql.size())
        return EC_IllegalCall;

    auto best_params = params[ql[0].first];

    return prepare(best_params.first, best_params.second);
}

size_t DicomMetadataDocument::parts() const
{
    return 1;
}

std::pair<std::string, std::unique_ptr<Writer>> DicomMetadataDocument::writer(size_t part)
{
    (void) part;

    std::pair<std::string, std::unique_ptr<Writer>> r;

    if (part != 0 || !m_source || !m_source->getDataset())
        return r;

    if (m_doc_type == DocumentType::ApplicationDicomJSON)
        r.first = "application/dicom+json";
    else
        r.first = "application/dicom+xml";

    r.first += std::string("; transfer-syntax=").append(DcmXfer(m_source->getDataset()->getCurrentXfer()).getXferID());
    r.second = m_writer->clone();

    return r;
}

std::vector<std::pair<std::string, somi::repr::Parameters>> DicomMetadataDocument::mimeTypes() const
{
    std::vector<std::pair<std::string, somi::repr::Parameters>> r;

    if (!m_source)
        return r;

    const DcmDataset* dataSet = m_source->getDataset();
    if (!dataSet)
    {
        return r;
    }

    r.emplace_back("application/dicom+json", somi::repr::Parameters());
    r.emplace_back("application/dicom+xml", somi::repr::Parameters());

    return r;
}

}
}