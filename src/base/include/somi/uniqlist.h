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

#ifndef NSSOMI_BASE_UNIQUE_LIST_H
#define NSSOMI_BASE_UNIQUE_LIST_H

#include <list>
#include <functional>
#include <unordered_map>

namespace somi
{

// связный список из элементов T идентифицируемых по Key
// который заменяет существующий дубликат при добавлении нового элемента (MT-небезопасен)
template<typename Key, typename T>
class UniqueList
{
public:
    typedef T value_type;
    typedef value_type& reference;
    typedef const value_type& const_reference;

public:
    UniqueList()
    {
    }

public:
    // очистка содержимого списка
    void clear()
    {
        m_data_map.clear();
        m_data_list.clear();
    }

    void push_back(Key&& key, T&& value, std::function<void(const Key&, const T&)> reader = nullptr)
    {
        auto it = m_data_map.find(key);
        if (it != m_data_map.end())
        {
            if (reader)
                reader(it->second->first, it->second->second);
            it->second->second = std::move(value);
            return;
        }
        m_data_map.emplace(key, m_data_list.emplace(m_data_list.end(), std::move(key), std::move(value)));
    }

    void push_back(const Key& key, T&& value, std::function<void(const Key&, const T&)> reader = nullptr)
    {
        auto it = m_data_map.find(key);
        if (it != m_data_map.end())
        {
            if (reader)
                reader(it->second->first, it->second->second);
            it->second->second = std::move(value);
            return;
        }
        m_data_map.emplace(key, m_data_list.emplace(m_data_list.end(), key, std::move(value)));
    }

    void push_back(const Key& key, const T& value, std::function<void(const Key&, const T&)> reader = nullptr)
    {
        auto it = m_data_map.find(key);
        if (it != m_data_map.end())
        {
            if (reader)
                reader(it->second->first, it->second->second);
            it->second->second = value;
            return;
        }
        m_data_map.emplace(key, m_data_list.emplace(m_data_list.end(), key, value));
    }

    reference front()
    {
        return m_data_list.front().second;
    }

    const_reference front() const
    {
        return m_data_list.front().second;
    }

    reference back()
    {
        return m_data_list.back().second;
    }

    const_reference back() const
    {
        return m_data_list.back().second;
    }

    void pop_back()
    {
        m_data_map.erase(m_data_list.back().first);
        m_data_list.pop_back();
    }

    T pop_back_value()
    {
        if (m_data_list.empty())
        {
            throw std::out_of_range("Empty list");
        }
        m_data_map.erase(m_data_list.back().first);
        T value = std::move(m_data_list.back().second);
        m_data_list.pop_back();
        return value;
    }

    void pop_front()
    {
        m_data_map.erase(m_data_list.front().first);
        m_data_list.pop_front();
    }

protected:
    std::list<std::pair<Key, T>> m_data_list;
    std::unordered_map<Key, typename std::list<std::pair<Key, T>>::iterator> m_data_map;

public:
    // текущий размер списка
    decltype(m_data_list)::size_type size() const
    {
        return m_data_list.size();
    }
};

}
#endif  /// NSSOMI_BASE_UNIQUE_LIST_H