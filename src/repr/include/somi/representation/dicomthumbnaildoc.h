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

#ifndef NSSOMI_REPR_DICOMTHUMBNAILDOC_H
#define NSSOMI_REPR_DICOMTHUMBNAILDOC_H

#include <somi/representation/dicomdoc.h>
#include <stddef.h>
#include <string>

class DcmFileFormat;

/*
 image/jpeg
 image/png
*/

namespace somi
{
namespace repr
{
enum class DocumentType;

class DicomThumbnailDocument : public DicomDocument
{
public:
    DicomThumbnailDocument(DcmFileFormat& source);

    OFCondition prepare(const DicomDocumentParameters& params, const DicomDocumentView& view) override;
    OFCondition prepare_best_of(const std::vector<std::pair<DicomDocumentParameters, DicomDocumentView>>& params) override;

    size_t parts() const override;

    std::pair<std::string, std::unique_ptr<Writer>> writer(size_t part) override;

    std::vector<std::pair<std::string, somi::repr::Parameters>> mimeTypes() const override;

protected:
private:
    DocumentType m_doc_type;
};

}
}
#endif