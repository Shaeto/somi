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

#ifndef NSSOMI_DICOM_TO_JSON_H
#define NSSOMI_DICOM_TO_JSON_H

#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmdata/dcjson.h>
#include <somi/utils/urlstring.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/ofstd/ofstdinc.h>
#include <dcmtk/ofstd/ofstring.h>
#include <sys/types.h>
#include <vector>
#include <iosfwd>
#include <string>

namespace somi
{

namespace dicom
{

// 64 KBytes
#define SOMI_DEFAULT_MIN_JSON_BULK_DATA_SIZE 64

/** Class for handling DICOM Web JSON format options.
 * inherited from the DCMTK compact JSON formatter
 * generates full path to nested dicom tags for bulk uri
 * limits maximum length of inline binary data
 */
class DcmJsonFormat : public DcmJsonFormatCompact
{
public:
    /** Constructor
     *  @param printMetaInfo parameter that defines if meta information should be written
     *  @param minBulkDataSize parameter that defines the limit for the minimum length of data
     *    allowed to be presented as bulk. if parameter is negative no bulk data will be produced
     *  @param bulkURIPrefix parameter that defines prefix for the resulting URI to output
     */
    explicit DcmJsonFormat(
        const bool printMetaInfo_ = true, ssize_t minBulkDataSize_ = -1, const std::string& bulkURIPrefix_ = "");

protected:
    /** write an attribute as BulkDataURI.
     *  @param out output stream
     *  @param elem element to be written
     *  @param extension file name extension
     *  @return EC_Normal if successful, an error code otherwise
     */
    OFCondition writeBulkData(STD_NAMESPACE ostream& out, DcmElement& elem, const char* extension = ".bin") override;

private:
    /** Internal structure representing one level of the dicom path
     */
    struct _tree_node
    {
        DcmTagKey tag;
        unsigned int itemNo;
    };

    /** List of nodes representing full path to the current leaf of dicom tree
     */
    std::vector<_tree_node> m_listCurrentPath;

    void getBulkDataURIPrefix(OFString& prefix) const override;

    /** Adds new level of the dicom tree to current path
     */
    void levelDown(const DcmTagKey& tag, unsigned int itemNo) override;

    /** Removes last element from the current path
     */
    void levelUp() override;
};

}
}
#endif  // NSSOMI_DICOM_TO_JSON_H