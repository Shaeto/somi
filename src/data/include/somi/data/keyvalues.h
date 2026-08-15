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

#ifndef NSSOMI_KEYVALUES_H
#define NSSOMI_KEYVALUES_H

#include <string>
#include <dcmtk/ofstd/ofcond.h>

namespace somi
{

namespace data
{

class KeyValues
{
public:
    virtual ~KeyValues() {};

    virtual OFCondition open() = 0;

    virtual OFCondition checkExists(const std::string& key, bool& exists) = 0;
    virtual OFCondition getValue(const std::string& key, std::string& value, unsigned int lifetime = 0) = 0;
    virtual OFCondition setValue(const std::string& key, unsigned int lifetime, const std::string& value) = 0;

    virtual OFCondition checkObjects() = 0;

protected:
    static constexpr unsigned int nMaximumKeyLifetime = (10 * 365 * 24 * 60 * 60);
};

OFCondition InitKeyValues(bool use_pgsql, const std::string& conn_str);
void FreeKeyValues();

// common wrapper
KeyValues* getKeyValues();

}
}
#endif // NSSOMI_KEYVALUES_H