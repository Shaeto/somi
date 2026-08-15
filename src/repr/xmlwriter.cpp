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

#include <somi/representation/xmlwriter.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/representation/metadatawriter.h>
#include <iosfwd>

class DcmFileFormat;

namespace somi
{
namespace repr
{

DicomXmlWriter::DicomXmlWriter(DcmFileFormat& source) : DicomMetadataWriter(source)
{
}

OFCondition DicomXmlWriter::write(std::ostream& output)
{
    auto dset = getDcmDataset();
    if (dset == nullptr)
        return EC_IllegalCall;

    return dset->writeXML(output, DCMTypes::XF_useNativeModel | DCMTypes::XF_smallEncodeBase64);
}

}
}