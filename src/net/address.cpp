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

#include <somi/net/address.h>

namespace somi
{

namespace net
{

const std::unordered_map<std::string_view, Scheme::Type> Scheme::m_types = { { "*", Type::any },
    { "anydicom", Scheme::Type::anydicom },
    { "anydicomnet", Scheme::Type::anydicomnet },
    { "anydicomweb", Scheme::Type::anydicomweb },
    { "anyhl7net", Scheme::Type::anyhl7net },
    { "dicom", Scheme::Type::dicom },
    { "dicoms", Scheme::Type::dicoms },
    { "dicomweb", Scheme::Type::dicomweb },
    { "dicomwebs", Scheme::Type::dicomwebs },
    { "hl7", Scheme::Type::hl7 },
    { "hl7s", Scheme::Type::hl7s },
    { "http", Scheme::Type::http },
    { "https", Scheme::Type::https },
    { "ws", Scheme::Type::ws },
    { "ws+unix", Scheme::Type::wsunix },
    { "wss", Scheme::Type::wss },
    { "fhir", Scheme::Type::fhir },
    { "fhirs", Scheme::Type::fhirs },
    { "gch", Scheme::Type::gch },
    { "gcs", Scheme::Type::gcs },
    { "s3", Scheme::Type::s3 },
    { "file", Scheme::Type::file },
    { "unix", Scheme::Type::unix },
    { "config", Scheme::Type::config },
    { "aws-s3", Scheme::Type::aws_s3 },
    { "tcp", Scheme::Type::tcp } };

std::string to_string(const std::vector<Address>& addresses)
{
    std::string s;

    for (const auto& a : addresses)
    {
        std::string st = a.toString();

        if (st.length())
        {
            if (s.length())
                s += ",";
            s += st;
        }
    }
    return s;
}

}
}