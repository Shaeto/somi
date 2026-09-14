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