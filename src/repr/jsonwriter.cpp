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

#include <somi/representation/jsonwriter.h>
#include <somi/dicom/dcm2json.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/ofstd/ofcond.h>
#include <sys/types.h>
#include <somi/representation/metadatawriter.h>
#include <iosfwd>
#include <string>

class DcmFileFormat;

namespace somi
{
namespace data {
class object;
}  // namespace data

namespace repr
{

DicomJsonWriter::DicomJsonWriter(
    DcmFileFormat& source, bool printMetaInfo, ssize_t minBulkDataSize, const std::string& bulkURI)
: DicomMetadataWriter(source)
, m_printMetaInfo(printMetaInfo)
, m_minBulkDataSize(minBulkDataSize)
, m_bulkURI(bulkURI)
{
}

DicomJsonWriter::DicomJsonWriter(
    const somi::data::object& source, bool printMetaInfo, ssize_t minBulkDataSize, const std::string& bulkURI)
: DicomMetadataWriter(source)
, m_printMetaInfo(printMetaInfo)
, m_minBulkDataSize(minBulkDataSize)
, m_bulkURI(bulkURI)
{
}

OFCondition DicomJsonWriter::write(std::ostream& output)
{
    somi::dicom::DcmJsonFormat format(m_printMetaInfo, m_minBulkDataSize, m_bulkURI);
    auto dset = getDcmDataset();
    if (dset == nullptr)
        return EC_IllegalCall;

    return dset->writeJsonExt(output, format, true, false);
}

}
}