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