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

#include <somi/properties/dicom/json_syntaxconf.h>
#include <somi/error.h>
#include <somi/properties/error.h>
#include <somi/dicom/syntax.h>
#include <somi/properties/dicom/syntaxconf.h>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "json/forwards.h"
#include "json/value.h"

namespace somi
{

namespace props
{

OFCondition from_json(const Json::Value& value, somi::props::Dicom::SyntaxConfiguration& result, [[maybe_unused]] bool storage_operation)
{
    if (!value.isObject())
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "invalid type");

    result.clear();

    auto members = value.getMemberNames();
    for (const auto& m : members)
    {
        Json::Value xfers = value[m];
        if (!xfers.isArray())
            return makeOFCondition(
                OFM_somiprops, EPropCond_InvalidValue, OF_error, (std::string("invalid type of item \"") + m + "\"").c_str());

        std::vector<std::string> xfers_array;
        for (Json::ArrayIndex i = 0; i < xfers.size(); i++)
        {
            xfers_array.push_back(xfers[i].asString());
        }
        result.add(m, xfers_array);
    }

    return EC_Normal;
}

Json::Value to_json(const somi::dicom::TransferSyntaxArray& v, [[maybe_unused]] bool storage_operation)
{
    Json::Value r = Json::arrayValue;

    for (const auto& xfer : v.syntaxes())
    {
        r.append(xfer.to_string(true));
    }

    return r;
}

Json::Value to_json(const somi::props::Dicom::SyntaxConfiguration& v, bool storage_operation)
{
    Json::Value r = Json::objectValue;

    for (const auto& [abstract_syntax, transfer_syntaxes] : v.conf())
    {
        r[abstract_syntax.to_string(true)] = to_json(transfer_syntaxes, storage_operation);
    }

    return r;
}

}
}