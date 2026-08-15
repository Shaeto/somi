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

#ifndef NSSOMI_REPR_FRAMES_H
#define NSSOMI_REPR_FRAMES_H

#include <somi/representation/dicomwriter.h>

namespace somi
{
namespace repr
{

class DicomBulkDataWriter : public DicomWriter
{
public:
    DicomBulkDataWriter(DcmFileFormat& source);

    DicomBulkDataWriter(const DicomBulkDataWriter& that) = default;

    OFCondition frames(std::vector<int>& frames) const;
    OFCondition bulk_uri(std::string uri);
    OFCondition frame(int _frame);

    OFCondition prepare(E_TransferSyntax syntax) override;

    OFCondition write(std::ostream& output) override;

    std::unique_ptr<Writer> clone() const override
    {
        return std::unique_ptr<Writer>(new DicomBulkDataWriter(*this));
    }

protected:
private:
    int m_current_frame;
    int m_num_frames;
    std::string m_bulk_uri;

    OFCondition writeCompressedPixelData(DcmDataset* dataset, DcmElement* el, std::ostream& output);
    OFCondition writeUncompressedPixelData(DcmDataset* dataset, DcmElement* el, std::ostream& output);
    OFCondition writeOtherData(DcmDataset* dataset, DcmElement* el, std::ostream& output);
};

}
}
#endif