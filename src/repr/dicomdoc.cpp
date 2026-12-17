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

#include <somi/representation/dicomdoc.h>
#include <somi/representation/dicomfilewriter.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <somi/dicom/utils.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <somi/representation/mimes.h>
#include <somi/representation/view.h>
#include <algorithm>
#include <unordered_map>

/*
 APPLICATION/DICOM
*/

namespace somi
{
namespace repr
{

DicomDocument::DicomDocument(DcmFileFormat& source) : m_source(&source)
{
}

OFCondition DicomDocument::prepare(const DicomDocumentParameters& params, [[maybe_unused]] const DicomDocumentView& view)
{
    if (!m_source)
        return EC_IllegalParameter;

    DcmDataset* dataSet = m_source->getDataset();
    if (!dataSet)
    {
        return EC_IllegalParameter;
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

    DicomFileWriter* _writer = new DicomFileWriter(*m_source);
    m_writer.reset(_writer);

    return _writer->prepare(params.syntax);
}

OFCondition DicomDocument::prepare_best_of(const std::vector<std::pair<DicomDocumentParameters, DicomDocumentView>>& params)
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

    somi::dicom::Utils::DE_ObjectRecType objType = somi::dicom::Utils::ORT_Image;
    std::string objSOPClass;
    if (dataSet->findAndGetOFString(DCM_SOPClassUID, objSOPClass).good())
    {
        objType = somi::dicom::Utils::sopClassToRecordType(objSOPClass);
    }

    E_TransferSyntax current_syntax = dataSet->getCurrentXfer();
    DcmXfer current_xfer(current_syntax);

    std::vector<std::pair<size_t, float>> ql;
    for (size_t i = 0; i < params.size(); i++)
    {
        if (params[i].first.doc_type == DocumentType::ApplicationDicom)
        {
            E_TransferSyntax target_syntax = params[i].first.syntax;
            DcmXfer target_xfer(params[i].first.syntax);

            if (objType != somi::dicom::Utils::ORT_Image)
            {
                if (target_syntax != EXS_Unknown && current_syntax != target_syntax
                    && (target_xfer.isPixelDataCompressed() || target_xfer.usesEncapsulatedFormat()))
                {
                    // do not allow transcode to encapsulated syntaxes for non images (not sure this is correct)
                    continue;
                }
            }
            // calculate weight coefficient for this type
            float w = 0.0f;

            if (target_syntax == EXS_Unknown)
            {
                // any (and current) dicom transfer syntax is allowed for output
                if (current_xfer.isPixelDataCompressed())
                {
                    // for compressed objects we prefere to stay in the same syntax if possible
                    w += 0.5f;
                }
                else
                {
                    // no special prefs for basic source syntaxes
                }
            }
            else
            {
                // current dicom transfer syntax is allowed for output
                if (current_syntax == target_syntax)
                {
                    // transcode is not required
                    if (current_xfer.isPixelDataCompressed())
                    {
                        // for compressed objects we prefere to stay in the same syntax if possible
                        w += 0.5f;
                    }
                    else
                    {
                        // no special prefs for basic source syntaxes
                    }
                }
                else
                {
                    // this syntax will require data transcoding (recompression)
                    if (current_xfer.isPixelDataCompressed())
                    {
                        // definitely this is lowest priority for already compressed data
                    }
                    else
                    {
                        // in general this is good idea to compress raw data for fastest transfer to user
                        // subject for additional configuration parameter
                        // TODO: use compression methods matrix to get better coefficient
                        w += 0.25f;
                    }
                }
            }
            // increase weight if this type do not require change of dicom character set
            if (!params[i].first.charset.length() || params[i].first.charset == source_charset)
                w += 0.2f;

            ql.emplace_back(i, w);
        }
    }
    // sort types by weight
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

size_t DicomDocument::parts() const
{
    return 1;
}

std::pair<std::string, std::unique_ptr<Writer>> DicomDocument::writer(size_t part)
{
    std::pair<std::string, std::unique_ptr<Writer>> r;

    if (part != 0 || !m_source || !m_source->getDataset())
        return r;

    r.first = std::string("application/dicom; transfer-syntax=")
                  .append(DcmXfer(m_source->getDataset()->getCurrentXfer()).getXferID());
    r.second = m_writer->clone();

    return r;
}

std::vector<std::pair<std::string, somi::repr::Parameters>> DicomDocument::mimeTypes() const
{
    std::vector<std::pair<std::string, somi::repr::Parameters>> r;

    if (!m_source)
        return r;

    DcmDataset* dataSet = m_source->getDataset();
    if (!dataSet)
    {
        return r;
    }

    DcmXfer xfer(dataSet->getOriginalXfer());
    std::string xferid(xfer.getXferID());

    r.emplace_back("application/dicom", somi::repr::Parameters({ { "transfer-syntax", xferid } }));
    r.emplace_back("application/dicom+json", somi::repr::Parameters({ { "transfer-syntax", xferid }, { "charset", "utf-8" } }));
    r.emplace_back("application/dicom+xml", somi::repr::Parameters({ { "transfer-syntax", xferid }, { "charset", "utf-8" } }));

    if (xfer.getXfer() != EXS_LittleEndianExplicit)
    {
        r.emplace_back(
            "application/dicom", somi::repr::Parameters({ { "transfer-syntax", std::string("1.2.840.10008.1.2.1") } }));
        r.emplace_back("application/dicom+json",
            somi::repr::Parameters({ { "transfer-syntax", "1.2.840.10008.1.2.1" }, { "charset", "utf-8" } }));
        r.emplace_back("application/dicom+xml",
            somi::repr::Parameters({ { "transfer-syntax", "1.2.840.10008.1.2.1" }, { "charset", "utf-8" } }));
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