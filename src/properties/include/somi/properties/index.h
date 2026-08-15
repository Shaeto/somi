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