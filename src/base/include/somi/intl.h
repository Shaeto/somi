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

#ifndef NSSOMI_INTL_CONV_CACHE_H
#define NSSOMI_INTL_CONV_CACHE_H

#include <mutex>
#include <list>

class DcmSpecificCharacterSet;

namespace somi
{

namespace intl
{

typedef std::pair<std::string, unsigned int> Key;

class SpecificCharacterSetWorker
{
public:
    SpecificCharacterSetWorker(const Key& key, std::unique_ptr<DcmSpecificCharacterSet> conv);

    virtual ~SpecificCharacterSetWorker();

    DcmSpecificCharacterSet* conv() const
    {
        return m_conv.get();
    }

    DcmSpecificCharacterSet* operator->()
    {
        return m_conv.get();
    }

    const Key& key() const
    {
        return m_key;
    }

protected:
private:
    Key m_key;
    std::unique_ptr<DcmSpecificCharacterSet> m_conv;
};

class SpecificCharacterSetCache
{
public:
    SpecificCharacterSetCache();

    virtual ~SpecificCharacterSetCache();

    std::unique_ptr<SpecificCharacterSetWorker> getConverter(std::string fromCharset, unsigned int flags);

    void freeConverter(std::unique_ptr<SpecificCharacterSetWorker> conv);

protected:
private:
    std::mutex m_mutex;
    std::map<Key, std::list<std::unique_ptr<SpecificCharacterSetWorker>>> m_cache;
};

}
}
#endif
