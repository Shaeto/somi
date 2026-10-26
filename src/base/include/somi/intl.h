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

#ifndef NSSOMI_INTL_CONV_CACHE_H
#define NSSOMI_INTL_CONV_CACHE_H

#include <mutex>
#include <list>
#include <map>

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
