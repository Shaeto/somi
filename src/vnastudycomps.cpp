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
