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

#ifndef NSSOMI_REPR_JSON_H
#define NSSOMI_REPR_JSON_H

#include <somi/representation/metadatawriter.h>

namespace somi
{
namespace repr
{

class DicomJsonWriter : public DicomMetadataWriter
{
public:
    DicomJsonWriter(DcmFileFormat& source, bool printMetaInfo, ssize_t minBulkDataSize, const std::string& bulkURI);

    DicomJsonWriter(
        const somi::data::object& source, bool printMetaInfo, ssize_t minBulkDataSize, const std::string& bulkURI);

    DicomJsonWriter(const DicomJsonWriter& that) = default;

    OFCondition write(std::ostream& output) override;

    std::unique_ptr<Writer> clone() const override
    {
        return std::unique_ptr<Writer>(new DicomJsonWriter(*this));
    }

protected:
private:
    bool m_printMetaInfo;
    ssize_t m_minBulkDataSize;
    std::string m_bulkURI;
};

}
}
#endif