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

#ifndef NSSOMI_REPR_DICOM_FILE_H
#define NSSOMI_REPR_DICOM_FILE_H

#include <somi/representation/dicomwriter.h>
#include <somi/representation/base.h>
#include <iosfwd>
#include <memory>

class DcmFileFormat;

namespace somi
{
namespace repr
{

class DicomFileWriter : public DicomWriter
{
public:
    DicomFileWriter(DcmFileFormat& source);

    DicomFileWriter(const DicomFileWriter& that) : DicomWriter(that)
    {
    }

    OFCondition write(std::ostream& output) override;

    std::unique_ptr<Writer> clone() const override
    {
        return std::unique_ptr<Writer>(new DicomFileWriter(*this));
    }

protected:
private:
};

}
}
#endif