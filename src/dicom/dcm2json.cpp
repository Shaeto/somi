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

DcmJsonFormat::DcmJsonFormat(const bool printMetaInfo_, ssize_t minBulkDataSize_, const std::string& bulkURIPrefix_)
: DcmJsonFormatCompact(printMetaInfo_)
{
    /// enable support for nan and inf in numbers
    setJsonExtensionEnabled(true);

    setMinBulkSize(minBulkDataSize_);
    setBulkURIPrefix(bulkURIPrefix_.c_str());
}

OFCondition DcmJsonFormat::writeBulkData(STD_NAMESPACE ostream& out, DcmElement& elem, [[maybe_unused]] const char* extension)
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