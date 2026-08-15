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

#include <somi/dicom/dcm2json.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdio.h>
#include <somi/utils/urlstring.h>

namespace somi
{

namespace dicom
{

DcmJsonFormat::DcmJsonFormat(const bool printMetaInfo, ssize_t minBulkDataSize, const std::string& bulkURIPrefix)
: DcmJsonFormatCompact(printMetaInfo)
{
    /// enable support for nan and inf in numbers
    setJsonExtensionEnabled(true);

    setMinBulkSize(minBulkDataSize);
    setBulkURIPrefix(bulkURIPrefix.c_str());
}

OFCondition DcmJsonFormat::writeBulkData(STD_NAMESPACE ostream& out, DcmElement& elem, const char* extension)
{
    DcmTagKey tagkey = elem.getTag();
    Uint32 len = elem.getLength();

    /* for an empty value field, we do not need to do anything */
    if (len > 0)
    {
        OFString bulkDataURI;
        char tagBuf[32];

        getBulkDataURIPrefix(bulkDataURI);
        snprintf(tagBuf, sizeof(tagBuf), "(%04X,%04X)", tagkey.getGroup(), tagkey.getElement());
        bulkDataURI += somi::url::Encode(tagBuf);

        /* return defined BulkDataURI associated with `tagKey` */
        printBulkDataURIPrefix(out);
        DcmJsonFormat::printString(out, bulkDataURI);
    }

    return EC_Normal;
}

void DcmJsonFormat::getBulkDataURIPrefix(OFString& prefix) const
{
    std::string path;

    char tagBuf[32];
    for (const auto& i : m_listCurrentPath)
    {
        snprintf(tagBuf, sizeof(tagBuf), "(%04X,%04X)[%u].", i.tag.getGroup(), i.tag.getElement(), i.itemNo);
        path += tagBuf;
    }

    std::string base_prefix;
    DcmJsonFormatCompact::getBulkDataURIPrefix(base_prefix);

    prefix = base_prefix + somi::url::Encode(path);
}

void DcmJsonFormat::levelDown(const DcmTagKey& tag, unsigned int itemNo)
{
    m_listCurrentPath.push_back({ tag, itemNo });
}

void DcmJsonFormat::levelUp()
{
    m_listCurrentPath.pop_back();
}

}
}