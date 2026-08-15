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
        const bool printMetaInfo = true, ssize_t minBulkDataSize = -1, const std::string& bulkURIPrefix = "");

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