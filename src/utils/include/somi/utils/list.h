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

#ifndef NSSOMI_ALIST_H
#define NSSOMI_ALIST_H

#include <stdint.h>
#include <string>
#include <string_view>

namespace somi
{

// страшно древний класс для работы со списком, омоложенный с помощью std::string_view
class list
{
public:
    struct alist_entry
    {
        struct alist_entry* next;
        unsigned int name_len;
        unsigned int value_len;
    };

protected:
    mutable struct alist_entry* m_Where;
    struct alist_entry* m_First;

public:
    list() noexcept
    {
        m_Where = m_First = NULL;
    }

    list(const list& that) noexcept
    {
        m_Where = m_First = NULL;
        *this = that;
    }

    list(list&& that) noexcept : m_Where(that.m_Where), m_First(that.m_First)
    {
        that.m_Where = nullptr;
        that.m_First = nullptr;
    }

    ~list();

    bool Add(
        std::string_view name, std::string_view value, bool onetoone = false, int max_name_len = -1, int max_value_len = -1);

    bool Add(std::string_view name, int16_t value, bool onetoone = false);
    bool Add(std::string_view name, int32_t value, bool onetoone = false);
    bool Add(std::string_view name, double value, bool onetoone = false);
    bool Add64(std::string_view name, int64_t value, bool onetoone = false);
    bool Add64(std::string_view name, uint64_t value, bool onetoone = false);

    bool Remove(std::string_view name);
    bool Remove(const list& that);

    /// move entries from old_list to ourselves/clear old_list
    void Slurp(list& old_list);

    std::string_view Find(std::string_view name, std::string_view def = std::string_view{}) const;

    int32_t Findi(std::string_view name, int32_t def = 0) const;
    int64_t Findi64(std::string_view name, int64_t def = 0) const;
    uint64_t Findu64(std::string_view name, uint64_t def = 0) const;

    // search for double in list
    double Findd(std::string_view name, double def = 0.0) const;

    void Start() const;

    bool Next(std::string_view& name, std::string_view& value) const;

    bool Next(std::string& name, std::string& value) const
    {
        std::string_view n, v;
        if (!Next(n, v) || n.data() == nullptr || v.data() == nullptr)
            return false;
        name = n;
        value = v;
        return true;
    }

    // parse string
    // onetoone = 0 - auto (no if list is not empty, yes if empty), 1 - yes, 2 - no
    bool Parse(std::string_view str, const char* delim = "|", char delim2 = '=', int onetoone = 0);
    std::string ToString(const char* delim = "|") const;

    // streaming
    bool Read(FILE* f, char delim = '=');
    bool Write(FILE* f, char delim = '=') const;

    void Clear();

    // sort list
    enum
    {
        sort_reverse = 1,
        sort_numeric = 2,
        sort_long_numeric = 4,
        sort_name = 0,
        sort_value = 8
    };

    // rearrange list into a sorted order
    bool Sort(int sort_flags = sort_name);

    // try multiple comma seperated values before default
    std::string_view MFind(std::string_view names, std::string_view def = std::string_view{}) const;

    // is list empty ?
    bool IsEmpty() const
    {
        return m_First == nullptr;
    }

    // how many elements are in list
    size_t GetCount(void) const;

    list& operator=(const list& that);
    list& operator+=(const list& that);

    void Reverse();

private:
};

}
#endif