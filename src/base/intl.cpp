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

#include <dcmtk/dcmdata/dcspchrs.h>
#include <somi/intl.h>
#include <dcmtk/ofstd/ofcond.h>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

namespace somi
{

namespace intl
{

SpecificCharacterSetWorker::SpecificCharacterSetWorker(const Key& key, std::unique_ptr<DcmSpecificCharacterSet> conv)
: m_key(key)
, m_conv(std::move(conv))
{
}

SpecificCharacterSetWorker::~SpecificCharacterSetWorker()
{
}

SpecificCharacterSetCache::SpecificCharacterSetCache()
{
}

SpecificCharacterSetCache::~SpecificCharacterSetCache()
{
}

std::unique_ptr<SpecificCharacterSetWorker> SpecificCharacterSetCache::getConverter(std::string fromCharset, unsigned int flags)
{
    std::unique_lock locker(m_mutex);

    // ключ элементов кэша
    auto key = Key{ fromCharset, flags };

    auto c = m_cache.find(key);
    // если список не пуст то он состоит из готовых к работе преобразователей
    if (c != m_cache.end() && c->second.size())
    {
        // забираем первый из списка
        std::unique_ptr<SpecificCharacterSetWorker> r(std::move(c->second.front()));
        c->second.pop_front();
        return r;
    }

    std::unique_ptr<DcmSpecificCharacterSet> e = std::make_unique<DcmSpecificCharacterSet>();
    OFCondition cond = e->selectCharacterSet(fromCharset);
    if (cond.bad())
    {
        return nullptr;
    }

    if (flags)
    {
        cond = e->setConversionFlags(flags);
        if (cond.bad())
        {
            return nullptr;
        }
    }

    return std::make_unique<SpecificCharacterSetWorker>(key, std::move(e));
}

void SpecificCharacterSetCache::freeConverter(std::unique_ptr<SpecificCharacterSetWorker> conv)
{
    std::unique_lock locker(m_mutex);

    auto c = m_cache.find(conv->key());
    if (c == m_cache.end())
    {
        auto r = m_cache.insert({ conv->key(), std::list<std::unique_ptr<SpecificCharacterSetWorker>>() });
        c = r.first;
    }
    c->second.emplace_back(std::move(conv));
}

}
}
