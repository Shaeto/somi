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
