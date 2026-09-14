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

#ifndef NSSOMI_PROPERTIES_INDEX_H
#define NSSOMI_PROPERTIES_INDEX_H

#include <string>

namespace somi
{

namespace props
{

class NumericIndex
{
public:
    typedef unsigned long data_type;

public:
    NumericIndex() noexcept
    {
        m_index = 0;
    }

    NumericIndex(data_type index) noexcept : m_index(index)
    {
    }

    NumericIndex(std::string index);

    data_type value() const
    {
        return m_index;
    }

    const NumericIndex& next()
    {
        m_index++;

        return *this;
    }

    operator std::string() const
    {
        return std::to_string(m_index);
    }

    operator data_type() const
    {
        return m_index;
    }

    bool operator==(const NumericIndex& b) const
    {
        return m_index == b.m_index;
    }

    bool operator!=(const NumericIndex& b) const
    {
        return m_index != b.m_index;
    }

    bool operator<(const NumericIndex& b) const
    {
        return m_index < b.m_index;
    }

    bool operator>(const NumericIndex& b) const
    {
        return m_index > b.m_index;
    }

    bool operator<=(const NumericIndex& b) const
    {
        return m_index <= b.m_index;
    }

    bool operator>=(const NumericIndex& b) const
    {
        return m_index >= b.m_index;
    }

    friend std::size_t hash_value(const NumericIndex& k) noexcept {
        return std::hash<somi::props::NumericIndex::data_type>()(k.value());
    }

private:
    data_type m_index;
};


class UUIDIndex
{
public:
    typedef std::string data_type;

public:
    UUIDIndex() noexcept;

    UUIDIndex(std::string index) noexcept : m_index(index)
    {
    }

    const data_type& value() const
    {
        return m_index;
    }

    const UUIDIndex& next();

    operator std::string() const
    {
        return m_index;
    }

    bool operator==(const UUIDIndex& b) const
    {
        return m_index == b.m_index;
    }

    bool operator!=(const UUIDIndex& b) const
    {
        return m_index != b.m_index;
    }

    bool operator<(const UUIDIndex& b) const
    {
        return m_index < b.m_index;
    }

    bool operator>(const UUIDIndex& b) const
    {
        return m_index > b.m_index;
    }

    bool operator<=(const UUIDIndex& b) const
    {
        return m_index <= b.m_index;
    }

    bool operator>=(const UUIDIndex& b) const
    {
        return m_index >= b.m_index;
    }

    friend std::size_t hash_value(const UUIDIndex& k) noexcept {
        return std::hash<somi::props::UUIDIndex::data_type>()(k.value());
    }

private:
    std::string m_index;
};

}
}

namespace std
{
template<>
struct hash<somi::props::NumericIndex>
{
    auto operator()(const somi::props::NumericIndex& b) const -> size_t
    {
        return hash<somi::props::NumericIndex::data_type>()(b.value());
    }
};

template<>
struct hash<somi::props::UUIDIndex>
{
    auto operator()(const somi::props::UUIDIndex& b) const -> size_t
    {
        return hash<somi::props::UUIDIndex::data_type>()(b.value());
    }
};
}
#endif  // NSSOMI_PROPERTIES_INDEX_H