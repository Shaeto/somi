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

#ifndef NSSOMI_BASE_UNIQUE_LIST_H
#define NSSOMI_BASE_UNIQUE_LIST_H

#include <concepts>
#include <cstddef>
#include <functional>
#include <list>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace somi
{

// связный список из элементов T идентифицируемых по Key
// который заменяет существующий дубликат при добавлении нового элемента (MT-небезопасен)
template<typename Key, typename T>
class UniqueList
{
private:
    using ListType = std::list<std::pair<const Key, T>>;
    using ListIterator = typename ListType::iterator;
    using KeyRef = std::reference_wrapper<const Key>;

    struct TransparentHash
    {
        using is_transparent = void;

        template<typename K>
        std::size_t operator()(const K& key) const noexcept
        {
            if constexpr (std::is_same_v<std::decay_t<K>, KeyRef>)
                return std::hash<Key>{}(key.get());
            else if constexpr (std::is_convertible_v<K, std::string_view> && std::is_same_v<Key, std::string>)
                return std::hash<std::string_view>{}(key);
            else
                return std::hash<std::decay_t<K>>{}(key);
        }
    };

    struct TransparentEqual
    {
        using is_transparent = void;

        template<typename K1, typename K2>
        bool operator()(const K1& lhs, const K2& rhs) const noexcept
        {
            return unwrap(lhs) == unwrap(rhs);
        }

    private:
        template<typename K>
        static decltype(auto) unwrap(const K& k) noexcept
        {
            if constexpr (std::is_same_v<std::decay_t<K>, KeyRef>)
                return k.get();
            else
                return (k);
        }
    };

public:
    using key_type = Key;
    using mapped_type = T;
    using value_type = std::pair<const Key, T>;
    using reference = T&;
    using const_reference = const T&;
    using iterator = typename ListType::iterator;
    using const_iterator = typename ListType::const_iterator;
    using reverse_iterator = typename ListType::reverse_iterator;
    using const_reverse_iterator = typename ListType::const_reverse_iterator;

    UniqueList() = default;

    UniqueList(const UniqueList&) = delete;
    UniqueList& operator=(const UniqueList&) = delete;
    UniqueList(UniqueList&&) noexcept = default;
    UniqueList& operator=(UniqueList&&) noexcept = default;

    // очистка содержимого списка
    void clear() noexcept
    {
        m_data_map.clear();
        m_data_list.clear();
    }

    // Базовая вставка / замена без коллбэка
    template<typename K = Key, typename V = T>
        requires std::constructible_from<Key, K&&> && std::constructible_from<T, V&&>
    void push_back(K&& key, V&& value)
    {
        auto it = find_in_map(key);
        if (it != m_data_map.end())
        {
            it->second->second = std::forward<V>(value);
            return;
        }

        insert_new(std::forward<K>(key), std::forward<V>(value));
    }

    // Вставка / замена с чтением старого элемента перед перезаписью
    template<typename K = Key, typename V = T, std::invocable<const Key&, const T&> Reader>
        requires std::constructible_from<Key, K&&> && std::constructible_from<T, V&&>
    void push_back(K&& key, V&& value, Reader&& reader)
    {
        auto it = find_in_map(key);
        if (it != m_data_map.end())
        {
            std::invoke(std::forward<Reader>(reader), it->second->first, it->second->second);
            it->second->second = std::forward<V>(value);
            return;
        }

        insert_new(std::forward<K>(key), std::forward<V>(value));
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
        if (m_data_list.empty())
            return;
        m_data_map.erase(std::cref(m_data_list.back().first));
        m_data_list.pop_back();
    }

    T pop_back_value()
    {
        if (m_data_list.empty())
            throw std::out_of_range("Empty list");

        m_data_map.erase(std::cref(m_data_list.back().first));
        T value = std::move(m_data_list.back().second);
        m_data_list.pop_back();
        return value;
    }

    void pop_front()
    {
        if (m_data_list.empty())
            return;
        m_data_map.erase(std::cref(m_data_list.front().first));
        m_data_list.pop_front();
    }

    // Поиск элемента по ключу
    template<typename K = Key>
    iterator find(const K& key)
    {
        auto it = find_in_map(key);
        return (it != m_data_map.end()) ? it->second : m_data_list.end();
    }

    // Поиск элемента по ключу
    template<typename K = Key>
    const_iterator find(const K& key) const
    {
        auto it = find_in_map(key);
        return (it != m_data_map.end()) ? it->second : m_data_list.cend();
    }

    // Проверка на наличие ключа
    template<typename K = Key>
    bool contains(const K& key) const
    {
        return find_in_map(key) != m_data_map.end();
    }

    // Удаление по ключу. Возвращает признак успеха удаления
    template<typename K = Key>
    bool erase(const K& key)
    {
        auto it = find_in_map(key);
        if (it == m_data_map.end())
            return false;

        auto list_it = it->second;
        m_data_map.erase(it);
        m_data_list.erase(list_it);
        return true;
    }

    // Удаление по итератору. Возвращает итератор на следующий элемент
    iterator erase(const_iterator pos)
    {
        m_data_map.erase(std::cref(pos->first));
        return m_data_list.erase(pos);
    }

    auto size() const noexcept
    {
        return m_data_list.size();
    }
    bool empty() const noexcept
    {
        return m_data_list.empty();
    }

    iterator begin() noexcept
    {
        return m_data_list.begin();
    }
    const_iterator begin() const noexcept
    {
        return m_data_list.begin();
    }
    const_iterator cbegin() const noexcept
    {
        return m_data_list.cbegin();
    }

    iterator end() noexcept
    {
        return m_data_list.end();
    }
    const_iterator end() const noexcept
    {
        return m_data_list.end();
    }
    const_iterator cend() const noexcept
    {
        return m_data_list.cend();
    }

    reverse_iterator rbegin() noexcept
    {
        return m_data_list.rbegin();
    }
    const_reverse_iterator rbegin() const noexcept
    {
        return m_data_list.rbegin();
    }
    const_reverse_iterator crbegin() const noexcept
    {
        return m_data_list.crbegin();
    }

    reverse_iterator rend() noexcept
    {
        return m_data_list.rend();
    }
    const_reverse_iterator rend() const noexcept
    {
        return m_data_list.rend();
    }
    const_reverse_iterator crend() const noexcept
    {
        return m_data_list.crend();
    }

private:
    template<typename K, typename V>
    void insert_new(K&& key, V&& value)
    {
        auto list_it = m_data_list.emplace(m_data_list.end(), std::forward<K>(key), std::forward<V>(value));
        m_data_map.emplace(std::cref(list_it->first), list_it);
    }

    template<typename K>
    auto find_in_map(const K& key)
    {
        if constexpr (requires { m_data_map.find(key); })
            return m_data_map.find(key);
        else
            return m_data_map.find(Key(key));
    }

    template<typename K>
    auto find_in_map(const K& key) const
    {
        if constexpr (requires { m_data_map.find(key); })
            return m_data_map.find(key);
        else
            return m_data_map.find(Key(key));
    }

protected:
    ListType m_data_list;
    std::unordered_map<KeyRef, ListIterator, TransparentHash, TransparentEqual> m_data_map;
};

}  // namespace somi
#endif  /// NSSOMI_BASE_UNIQUE_LIST_H
