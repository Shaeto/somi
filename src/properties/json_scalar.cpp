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
#include <somi/properties/json_scalar.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/error.h>
#include <somi/properties/error.h>
#include <somi/properties/scalar.h>
#include <exception>
#include <string>

#include "json/value.h"

namespace somi
{

namespace props
{

OFCondition ScalarMeta_from_json(const Json::Value& node, ScalarMeta& m)
{
    if (!node.isObject())
        return EC_IllegalParameter;

    try
    {
        Json::Value j = node["updated"];
        if (j != Json::nullValue)
        {
            date8601_to_epoch(m.update_date, j.asString());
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
            OFM_somiprops, EPropCond_InvalidMeta, OF_error, (std::string("Invalid scalar meta: ") + e.what()).c_str());
    }

    return EC_Normal;
}

OFCondition ScalarMeta_to_json(Json::Value& node, const ScalarMeta& m)
{
    if (node != Json::nullValue && !node.isObject())
        return EC_IllegalParameter;

    if (m.updater.length())
        node["updater"] = m.updater;
    if (m.update_date)
        node["updated"] = epoch2local8601_str(m.update_date);

    return EC_Normal;
}

}
}