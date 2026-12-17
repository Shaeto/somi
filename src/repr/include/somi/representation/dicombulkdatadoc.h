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

#ifndef NSSOMI_REPR_DICOMBULKDATADOC_H
#define NSSOMI_REPR_DICOMBULKDATADOC_H

#include <somi/representation/dicomdoc.h>
#include <stddef.h>
#include <string>
#include <vector>

class DcmFileFormat;

/*
 application/octet-stream
*/

namespace somi
{
namespace repr
{
enum class DocumentType;

class DicomBulkDataDocument : public DicomDocument
{
public:
    DicomBulkDataDocument(DcmFileFormat& source);
    DicomBulkDataDocument(DcmFileFormat& source, std::string uri);
    DicomBulkDataDocument(DcmFileFormat& source, std::vector<unsigned int> frames);

    OFCondition prepare(const DicomDocumentParameters& params, const DicomDocumentView& view) override;
    OFCondition prepare_best_of(const std::vector<std::pair<DicomDocumentParameters, DicomDocumentView>>& params) override;

    size_t parts() const override;

    std::pair<std::string, std::unique_ptr<Writer>> writer(size_t part) override;

    std::vector<std::pair<std::string, somi::repr::Parameters>> mimeTypes() const override;

protected:
private:
    std::string m_bulk_uri;
    mutable std::vector<unsigned int> m_frames;
    DocumentType m_current_doc_type;
};

}
}
#endif