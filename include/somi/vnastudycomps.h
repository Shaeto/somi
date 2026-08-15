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

#ifndef NSSOMI_VNA_COMPRESSION_H
#define NSSOMI_VNA_COMPRESSION_H

#include <somi/net/address.h>
#include <somi/logfactory.h>
#include <somi/properties/vnastudycompressiontable.h>

class SomiVnaStudyCompressionManager : public SomiLogger
{
public:
    typedef somi::props::VnaStudyCompressionTable::index_type index_type;
    typedef somi::props::VnaStudyCompressionTable::entry_type entry_type;

    SomiVnaStudyCompressionManager();
    ~SomiVnaStudyCompressionManager() override;

    bool open();

    unsigned int getCount() const;
};

#endif  // NSSOMI_VNA_COMPRESSION_H