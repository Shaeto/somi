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
            float w = 0.25;
            if (!params[i].first.charset.length() || params[i].first.charset == source_charset)
                w += 0.5;
            ql.emplace_back(i, w);
        }
        else if (params[i].first.doc_type == DocumentType::ThumbnailPNG)
        {
            float w = 0.0;
            if (!params[i].first.charset.length() || params[i].first.charset == source_charset)
                w += 0.5;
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