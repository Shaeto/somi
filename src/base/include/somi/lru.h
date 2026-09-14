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

#ifndef NSSOMI_BASE_LRU_H
#define NSSOMI_BASE_LRU_H

#include <list>
#include <functional>
#include <unordered_map>
#include <mutex>
#include <shared_mutex>
#include <concepts>

namespace somi
{

// LRU кэш V по K без блокировки доступа (MT-небезопасен)
template<typename K, typename V, bool EnableMutex, typename H = std::hash<K>>
    requires std::equality_comparable<K>
class LRUCache
{
public:
    LRUCache(unsigned int max_size) : m_max_size(max_size)
    {
    }

public:
    // получение V по ключу K
    bool get(const K& key, std::function<void(const V& value)> reader) const
    {
        std::shared_lock lock(m_mutex);
        auto it = m_map.find(key);
        if (it == m_map.end())
            return false;

        if (reader)
            reader(it->second->second);
        return true;
    }

    // проверка существования записи по ключу K
    bool exists(const K& key) const
    {
        std::shared_lock lock(m_mutex);
        return m_map.find(key) != m_map.end();
    }

    // установка V для ключа K
    // @param reader - опциональная функция получающая данные об удаляемом из кэша элементе
    void set(const K& key, const V& value, std::function<void(const K& key, const V& value)> reader = nullptr)
    {
        std::unique_lock lock(m_mutex);

        auto it = m_map.find(key);
        if (it == m_map.end())
        {
            // новый ключ
            if (m_max_size != 0 && m_list.size() == m_max_size)
            {
                // кэш переполнился, удаляем самый старый элемент
                if (reader)
                    reader(m_list.back().first, m_list.back().second);
                m_map.erase(m_list.back().first);
                m_list.pop_back();
            }
            // новое значение помещаем в начало списка
            m_list.emplace_front(key, value);
            m_map.insert_or_assign(key, m_list.begin());
        }
        else
        {
            // изменение значения существующего
            m_list.splice(m_list.begin(), m_list, it->second);
            it->second->second = value;
        }
    }

    // установка V для ключа K с предварительным согласованием
    // @param check - функция получающая данные ключе, значениях и возвращающая true если установка разрешена
    // @param reader - опциональная функция получающая данные об удаляемом из кэша элементе
    // @return true если установка произошла успешно
    bool set_if(const K& key,
        const V& value,
        std::function<bool(const K& key, const V& value, const V* valueCur)> check,
        std::function<void(const K& key, const V& value)> reader = nullptr)
    {
        std::unique_lock lock(m_mutex);

        auto it = m_map.find(key);
        if (it == m_map.end())
        {
            // новый ключ
            if (check != nullptr && !check(key, value, nullptr))
                return false;
            if (m_max_size != 0 && m_list.size() == m_max_size)
            {
                // кэш переполнился, удаляем самый старый элемент
                if (reader)
                    reader(m_list.back().first, m_list.back().second);
                m_map.erase(m_list.back().first);
                m_list.pop_back();
            }
            // новое значение помещаем в начало списка
            m_list.emplace_front(key, value);
            m_map.insert_or_assign(key, m_list.begin());
        }
        else
        {
            // изменение значения существующего
            if (check != nullptr && !check(key, value, &it->second->second))
                return false;
            m_list.splice(m_list.begin(), m_list, it->second);
            it->second->second = value;
        }
        return true;
    }

    // удаление из хранилища всех элементов подходящих под критерий выбора
    void invalidate(std::function<bool(const K& key, const V& value)> matcher,
        std::function<void(const K& key, const V& value)> reader = nullptr)
    {
        std::vector<std::pair<typename decltype(m_list)::iterator, typename decltype(m_map)::iterator>> keys;
        {
            std::shared_lock lock(m_mutex);
            for (auto it = m_list.begin(); it != m_list.end(); ++it)
            {
                if (matcher(it->first, it->second))
                {
                    keys.emplace_back(it, m_map.find(it->first));
                    if (reader)
                        reader(it->first, it->second);
                }
            }
        }

        std::unique_lock lock(m_mutex);
        for (const auto& [list_it, map_it] : keys)
        {
            m_list.erase(list_it);
            m_map.erase(map_it);
        }
    }

    // удаление из хранилища записи по ключу K
    void erase(const K& key, std::function<void(const V& value)> reader = nullptr)
    {
        std::unique_lock lock(m_mutex);
        auto it = m_map.find(key);
        if (it == m_map.end())
            return;
        if (reader)
            reader(it->second->second);
        m_list.erase(it->second);
        m_map.erase(it);
    }

    // очистка содержимого кэша
    void clear()
    {
        std::unique_lock lock(m_mutex);
        m_list.clear();
        m_map.clear();
    }

    // очистка содержимого кэша с предварительным согласованием
    // @param check - функция разрешающая очистку кэша
    // @return true если очистка произошла успешно
    bool clear_if(std::function<bool()> check)
    {
        std::unique_lock lock(m_mutex);
        if (check != nullptr && !check())
            return false;
        m_list.clear();
        m_map.clear();
        return true;
    }

protected:
    // максимальное количество элементов в кэше,
    // при превышении старые элементы удалятся
    unsigned int m_max_size;

    // выбор типа мьютекса - настоящий или фиктивный
    struct dummy_shared_mutex
    {
        void lock()
        {
        }
        bool try_lock()
        {
            return true;
        }
        void unlock()
        {
        }

        void lock_shared()
        {
        }
        bool try_lock_shared()
        {
            return true;
        }
        void unlock_shared()
        {
        }
    };
    using mutex_type = std::conditional_t<EnableMutex, std::shared_mutex, dummy_shared_mutex>;
    mutable mutex_type m_mutex;

    // основное хранилище пар ключ/значение
    std::list<std::pair<K, V>> m_list;
    // карта для быстрого доступа
    std::unordered_map<K, typename decltype(m_list)::iterator, H> m_map;

public:
    // получить текущее количество элементов в кэше
    decltype(m_list)::size_type size() const
    {
        return m_list.size();
    }
};

}
#endif  /// NSSOMI_BASE_LRU_H