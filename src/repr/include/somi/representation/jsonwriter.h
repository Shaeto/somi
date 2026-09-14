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