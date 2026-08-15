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