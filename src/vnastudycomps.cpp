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

#include <somi/vnastudycomps.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/vnastudycompressiontable.h>

SomiVnaStudyCompressionManager::SomiVnaStudyCompressionManager() : SomiLogger(getLogStorageFactory(), SOMI_DICOMVNA_LOG)
{
}

SomiVnaStudyCompressionManager::~SomiVnaStudyCompressionManager()
{
}

bool SomiVnaStudyCompressionManager::open()
{
    return true;
}

unsigned int SomiVnaStudyCompressionManager::getCount() const
{
    return getPropertiesManager()->persistence().get_vnaStudyCompressionTable().size();
}
