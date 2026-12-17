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

#include <somi/representation/dicombulkdatadoc.h>
#include <somi/representation/dicombulkdatawriter.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <somi/dicom/utils.h>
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
#include <unordered_map>
#include <utility>

/*
 general fields + Uncompressed Pixel Data:
    * application/octet-stream

 Compressed Pixel Data:
    * image/jpeg
    * image/dicom-rle
    * image/jls
    * image/jp2
    * image/jpx
*/

namespace somi
{
namespace repr
{

struct _syntax_weight
{
    E_TransferSyntax syntax;
    float q;
};
static std::unordered_map<somi::repr::DocumentType, std::vector<_syntax_weight>> _DOCTYPES = {
    { DocumentType::ApplicationOctetStream, { { EXS_LittleEndianExplicit, 0.0f } } },  // 0.0..0.01
    { somi::repr::DocumentType::ImageJPEG,
        { { EXS_JPEGProcess14SV1, 0.043f },
            { EXS_JPEGProcess1, 0.042f },
            { EXS_JPEGProcess2_4, 0.041f },
            { EXS_JPEGProcess14, 0.040f } } },                                                                   // 0.04..0.05
    { somi::repr::DocumentType::ImageDicomRLE, { { EXS_RLELossless, 0.010f } } },                                // 0.01 .. 0.02
    { somi::repr::DocumentType::ImageJLS, { { EXS_JPEGLSLossless, 0.051f }, { EXS_JPEGLSLossy, 0.050f } } },     // 0.05..0.06
    { somi::repr::DocumentType::ImageJP2, { { EXS_JPEG2000LosslessOnly, 0.031f }, { EXS_JPEG2000, 0.030f } } },  // 0.03 .. 0.04
    { somi::repr::DocumentType::ImageJPX,
        { { EXS_JPEG2000MulticomponentLosslessOnly, 0.021f }, { EXS_JPEG2000Multicomponent, 0.020f } } }  // 0.02..0.03
};

DicomBulkDataDocument::DicomBulkDataDocument(DcmFileFormat& source) : DicomDocument(source)
{
    m_current_doc_type = DocumentType::ApplicationOctetStream;
}

DicomBulkDataDocument::DicomBulkDataDocument(DcmFileFormat& source, std::string uri) : DicomDocument(source), m_bulk_uri(uri)
{
    m_current_doc_type = DocumentType::ApplicationOctetStream;
}

DicomBulkDataDocument::DicomBulkDataDocument(DcmFileFormat& source, std::vector<unsigned int> frames)
: DicomDocument(source)
, m_frames(std::move(frames))
{
    m_current_doc_type = DocumentType::ApplicationOctetStream;
}

OFCondition DicomBulkDataDocument::prepare(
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

        if (source_charset != params.charset)
        {
            OFCondition cond = dataSet->convertCharacterSet(params.charset, DCMTypes::CF_discardIllegal);
            if (cond.bad())
                return cond;
        }
    }

    DicomBulkDataWriter* _writer = new DicomBulkDataWriter(*m_source);
    m_writer.reset(_writer);

    _writer->bulk_uri(m_bulk_uri);
    m_current_doc_type = params.doc_type;

    return _writer->prepare(params.syntax);
}

OFCondition DicomBulkDataDocument::prepare_best_of(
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
    DcmXfer current_xfer(current_syntax);

    std::vector<std::pair<DicomDocumentParameters, DicomDocumentView>> ql;
    for (size_t i = 0; i < params.size(); i++)
    {
        auto it = _DOCTYPES.find(params[i].first.doc_type);
        if (it == _DOCTYPES.end())
            continue;

        for (auto doc_syntax : it->second)
        {
            if (params[i].first.syntax == EXS_Unknown || params[i].first.syntax == doc_syntax.syntax)
            {
                float w = params[i].first.q + doc_syntax.q;

                E_TransferSyntax target_syntax = doc_syntax.syntax;
                DcmXfer target_xfer(target_syntax);

                if (target_syntax == current_syntax)
                {
                    w += 0.5f;
                }
                ql.emplace_back(DicomDocumentParameters(params[i].first.doc_type, params[i].first.charset, target_syntax, w),
                    params[i].second);
            }
        }
    }
    // sort types by weight
    std::sort(ql.begin(),
        ql.end(),
        [](const auto& a, const auto& b)
        {
            return a.first.q > b.first.q;
        });

    if (!ql.size())
        return EC_IllegalCall;

    auto best_params = ql[0];

    return prepare(best_params.first, best_params.second);
}


size_t DicomBulkDataDocument::parts() const
{
    if (m_frames.size() == 0)
    {
        const DicomBulkDataWriter* p = reinterpret_cast<DicomBulkDataWriter*>(m_writer.get());
        if (p)
        {
            p->frames(m_frames);
        }
    }
    return m_frames.size();
}

std::pair<std::string, std::unique_ptr<Writer>> DicomBulkDataDocument::writer(size_t part)
{
    std::pair<std::string, std::unique_ptr<Writer>> r;

    if (!m_source || !m_source->getDataset())
        return r;

    auto num_parts = parts();

    if (part >= num_parts)
        return r;

    DicomBulkDataWriter* p = reinterpret_cast<DicomBulkDataWriter*>(m_writer.get());
    if (!p)
        return r;

    p->frame(m_frames[part] - 1);

    r.first = (to_string(m_current_doc_type) + "; transfer-syntax=")
                  .append(DcmXfer(m_source->getDataset()->getCurrentXfer()).getXferID());
    r.second = m_writer->clone();

    return r;
}

std::vector<std::pair<std::string, somi::repr::Parameters>> DicomBulkDataDocument::mimeTypes() const
{
    std::vector<std::pair<std::string, somi::repr::Parameters>> r;

    if (!m_source)
        return r;

    DcmDataset* dataSet = m_source->getDataset();
    if (!dataSet)
    {
        return r;
    }

    r.emplace_back(
        "application/octet-stream", somi::repr::Parameters({ { "transfer-syntax", std::string("1.2.840.10008.1.2.1") } }));

    std::string objSOPClass;

    if (dataSet->findAndGetOFString(DCM_SOPClassUID, objSOPClass).good())
    {
        if (somi::dicom::Utils::sopClassToRecordType(objSOPClass) == somi::dicom::Utils::ORT_Image)
        {
            r.emplace_back("image/jpeg", somi::repr::Parameters());
        }
    }

    return r;
}

}
}