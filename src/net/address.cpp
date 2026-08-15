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