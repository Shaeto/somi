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

#ifndef NSSOMI_PROPERTIES_JSON_TABLE_H
#define NSSOMI_PROPERTIES_JSON_TABLE_H

#include <json/value.h>

#include <somi/properties/table.h>

namespace somi
{

namespace props
{

OFCondition TableEntryMeta_from_json(const Json::Value& node, EntryMeta& m);
OFCondition TableEntryMeta_to_json(Json::Value& node, const EntryMeta& m);

}
}
#endif  // NSSOMI_PROPERTIES_JSON_TABLE_H