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

#ifndef NSSOMI_PROPERTIES_DICOM_SYNTAXCONFIGURATION_JSON_H
#define NSSOMI_PROPERTIES_DICOM_SYNTAXCONFIGURATION_JSON_H

#include <dcmtk/ofstd/ofcond.h>
#include <json/value.h>
#include <somi/properties/dicom/syntaxconf.h>

namespace somi
{

namespace props
{
namespace Dicom {
class SyntaxConfiguration;
}  // namespace Dicom

OFCondition from_json(const Json::Value& value, somi::props::Dicom::SyntaxConfiguration& result, bool storage_operation = true);
Json::Value to_json(const somi::props::Dicom::SyntaxConfiguration& v, bool storage_operation = true);

}
}
#endif  // NSSOMI_PROPERTIES_DICOM_SYNTAXCONFIGURATION_JSON_H