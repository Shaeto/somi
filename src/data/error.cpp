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

#include <dcmtk/ofstd/ofcond.h>

#include <somi/error.h>
#include <somi/data/error.h>

/* ---------- global condition constants ---------- */

makeOFConditionConst(EC_SomiDataNoData, OFM_somidata, ESomiData_NoData, OF_error, "No data");
makeOFConditionConst(EC_SomiDataInvalidType, OFM_somidata, ESomiData_InvalidType, OF_error, "Invalid type");
makeOFConditionConst(EC_SomiDataKeyValueNotFound, OFM_somidata, ESomiData_KeyValuesNotFound, OF_error, "Key not found");
