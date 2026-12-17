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

#include <somi/representation/dicomthumbnaildoc.h>
#include <somi/representation/jpegwriter.h>
#include <somi/representation/pngwriter.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dctypes.h>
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
    image/jpeg
    image/png
*/

namespace somi
{
namespace repr
{

DicomThumbnailDocument::DicomThumbnailDocument(DcmFileFormat& source) : DicomDocument(source)
{
    m_doc_type = DocumentType::Unknown;
}

OFCondition DicomThumbnailDocument::prepare(const DicomDocumentParameters& params, const DicomDocumentView& view)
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

    if (params.doc_type == DocumentType::ThumbnailJPEG)
    {
        DicomJpegWriter* _writer = new DicomJpegWriter(*m_source);
        m_writer.reset(_writer);
        if (view.has_viewport)
            _writer->set_viewport(view.vw, view.vh);
        if (view.has_window)
            _writer->set_window(view.window_center, view.window_width);
    }
    else if (params.doc_type == DocumentType::ThumbnailPNG)
    {
        DicomPngWriter* _writer = new DicomPngWriter(*m_source);
        m_writer.reset(_writer);
        if (view.has_viewport)
            _writer->set_viewport(view.vw, view.vh);
        if (view.has_window)
            _writer->set_window(view.window_center, view.window_width);
    }
    else
        return EC_IllegalCall;

    m_doc_type = params.doc_type;

    // do we need prepare for thumbnails ?
    // return _writer->prepare(params.syntax);

    return EC_Normal;
}

OFCondition DicomThumbnailDocument::prepare_best_of(
    const std::vector<std::pair<DicomDocumentParameters, DicomDocumentView>>& params)
{
    if (!m_source)
        return EC_IllegalCall;

    DcmDataset* dataSet = m_source->getDataset();
    if (!dataSet)
    {
        return EC_IllegalCall;
    }

    // is it really necessary now ?
    std::string source_charset;
    dataSet->findAndGetOFStringArray(DCM_SpecificCharacterSet, source_charset);

    std::vector<std::pair<size_t, float>> ql;
    for (size_t i = 0; i < params.size(); i++)
    {
        if (params[i].first.doc_type == DocumentType::ThumbnailJPEG)
        {
            float w = 0.25f;
            if (!params[i].first.charset.length() || params[i].first.charset == source_charset)
                w += 0.5f;
            ql.emplace_back(i, w);
        }
        else if (params[i].first.doc_type == DocumentType::ThumbnailPNG)
        {
            float w = 0.0f;
            if (!params[i].first.charset.length() || params[i].first.charset == source_charset)
                w += 0.5f;
            ql.emplace_back(i, w);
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

size_t DicomThumbnailDocument::parts() const
{
    return 1;
}

std::pair<std::string, std::unique_ptr<Writer>> DicomThumbnailDocument::writer(size_t part)
{
    std::pair<std::string, std::unique_ptr<Writer>> r;

    if (part != 0 || !m_source || !m_source->getDataset())
        return r;

    if (m_doc_type == DocumentType::ThumbnailJPEG)
        r.first = "image/jpeg";
    else
        r.first = "image/png";

    r.second = m_writer->clone();

    return r;
}

std::vector<std::pair<std::string, somi::repr::Parameters>> DicomThumbnailDocument::mimeTypes() const
{
    std::vector<std::pair<std::string, somi::repr::Parameters>> r;

    if (!m_source)
        return r;

    const DcmDataset* dataSet = m_source->getDataset();
    if (!dataSet)
    {
        return r;
    }

    r.emplace_back("image/jpeg", somi::repr::Parameters());
    r.emplace_back("image/png", somi::repr::Parameters());

    return r;
}

}
}