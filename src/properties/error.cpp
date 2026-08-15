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

#include <dcmtk/ofstd/ofcond.h>

#include <somi/error.h>
#include <somi/properties/error.h>

/* ---------- global condition constants ---------- */

makeOFConditionConst(EC_PropTableDuplicatedEntry, OFM_somiprops, EPropCond_DuplicatedEntry, OF_error, "Duplicated entry");
makeOFConditionConst(EC_PropNoData, OFM_somiprops, EPropCond_NoData, OF_error, "No data");
makeOFConditionConst(EC_PropEntryChanged, OFM_somiprops, EPropCond_EntryChanged, OF_ok, "Entry data changed");
makeOFConditionConst(EC_PropEntryNotFound, OFM_somiprops, EPropCond_EntryNotFound, OF_ok, "Entry not found");
