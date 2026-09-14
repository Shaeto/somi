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

#include <somi/utils/utils.h>
#include <somi/properties/json_table.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/error.h>
#include <somi/properties/entry.h>
#include <somi/properties/error.h>
#include <exception>
#include <string>

#include "json/value.h"

namespace somi
{

namespace props
{

OFCondition TableEntryMeta_from_json(const Json::Value& node, EntryMeta& m)
{
    if (!node.isObject())
        return EC_IllegalParameter;

    try
    {
        Json::Value j = node["created"];
        if (j != Json::nullValue)
        {
            date8601_to_epoch(m.create_date, j.asString());
        }
        j = node["updated"];
        if (j != Json::nullValue)
        {
            date8601_to_epoch(m.update_date, j.asString());
        }
        j = node["creator"];
        if (j != Json::nullValue)
        {
            m.creator = j.asString();
        }
        j = node["updater"];
        if (j != Json::nullValue)
        {
            m.updater = j.asString();
        }
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(
            OFM_somiprops, EPropCond_InvalidMeta, OF_error, (std::string("Invalid entry meta: ") + e.what()).c_str());
    }

    return EC_Normal;
}

OFCondition TableEntryMeta_to_json(Json::Value& node, const EntryMeta& m)
{
    if (node != Json::nullValue && !node.isObject())
        return EC_IllegalParameter;

    if (m.creator.length())
        node["creator"] = m.creator;
    if (m.create_date)
        node["created"] = epoch2local8601_str(m.create_date);
    if (m.updater.length())
        node["updater"] = m.updater;
    if (m.update_date)
        node["updated"] = epoch2local8601_str(m.update_date);

    return EC_Normal;
}

}
}