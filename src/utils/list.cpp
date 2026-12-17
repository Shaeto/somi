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

#include <string.h>
#include <dcmtk/config/osconfig.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>

#ifndef _MSC_VER
#include <inttypes.h>
#endif

#include <somi/utils/list.h>
#include <somi/utils/strutil.h>
#include <charconv>
#include <string>
#include <string_view>
#include <system_error>

namespace somi
{

#define V(a) (reinterpret_cast<char*>(&((a)[1])))

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

list::~list()
{
    Clear();
}

bool list::Add(std::string_view name, std::string_view value, bool onetoone, int max_name_len, int max_value_len)
{
    struct alist_entry* tmp;
    bool ret;

    if (name.data() == nullptr || value.data() == nullptr)
        return false;

    if (!onetoone)
        ret = Remove(name);
    else
        ret = true;

    unsigned int name_len = static_cast<unsigned int>(name.length());
    unsigned int value_len = static_cast<unsigned int>(value.length());

    if (max_name_len > 0 && static_cast<unsigned int>(max_name_len) < name_len)
    {
        name_len = static_cast<unsigned int>(max_name_len);
    }
    if (max_value_len > 0 && static_cast<unsigned int>(max_value_len) < value_len)
    {
        value_len = static_cast<unsigned int>(max_value_len);
    }

    tmp = reinterpret_cast<alist_entry*>(malloc(sizeof(struct alist_entry) + size_t(name_len + 1 + value_len + 1)));
    if (tmp == nullptr)
        return false;

    tmp->name_len = name_len;
    tmp->value_len = value_len;
    tmp->next = m_First;
    m_First = tmp;
    memcpy(V(tmp), name.data(), size_t(name_len));
    V(tmp)[name_len] = 0;
    memcpy(V(tmp) + name_len + 1, value.data(), size_t(value_len));
    V(tmp)[name_len + 1 + value_len] = 0;

    return ret;
}

bool list::Add(std::string_view name, int16_t value, bool onetoone)
{
    std::string s = std::to_string(value);
    return Add(name, std::string_view{ s }, onetoone);
}

bool list::Add(std::string_view name, int32_t value, bool onetoone)
{
    std::string s = std::to_string(value);
    return Add(name, std::string_view{ s }, onetoone);
}

bool list::Add(std::string_view name, double value, bool onetoone)
{
    std::string s = std::to_string(value);
    return Add(name, std::string_view{ s }, onetoone);
}

bool list::Add64(std::string_view name, int64_t value, bool onetoone)
{
    std::string s = std::to_string(value);
    return Add(name, std::string_view{ s }, onetoone);
}

bool list::Add64(std::string_view name, uint64_t value, bool onetoone)
{
    std::string s = std::to_string(value);
    return Add(name, std::string_view{ s }, onetoone);
}

bool list::Remove(std::string_view name)
{
    struct alist_entry *tmp, *trail = NULL;

    if (name.data() == nullptr)
        return false;

#ifdef HAVE_PROTOTYPE_STRCASECMP
    for (tmp = m_First; tmp && (tmp->name_len != name.length() || strncasecmp(V(tmp), name.data(), name.length()));
         tmp = tmp->next)
#elif defined(HAVE_PROTOTYPE__STRICMP) || defined(_MSC_VER)
    for (tmp = m_First; tmp && (tmp->name_len != name.length() || strnicmp(V(tmp), name.data(), name.length()));
         tmp = tmp->next)
#else
    for (tmp = m_First; tmp && (tmp->name_len != name.length() || strncmp(V(tmp), name.data(), name.length())); tmp = tmp->next)
#endif
        ;
    if (!tmp)
        return true;

    if (m_Where == tmp)
        m_Where = m_Where->next;

    if (trail)
        trail->next = tmp->next;
    else
        m_First = tmp->next;

    free(tmp);
    return true;
}

bool list::Remove(const list& that)
{
    std::string_view name, value;

    that.Start();
    while (that.Next(name, value))
    {
        if (!Remove(name))
            return false;
    }

    return true;
}

int32_t list::Findi(std::string_view name, int32_t def) const
{
    const std::string_view sv = Find(name);
    if (sv.empty())
        return def;

    int32_t val = 0;
    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), val);
    if (ec != std::errc{})
        return def;

    return val;
}

int64_t list::Findi64(std::string_view name, int64_t def) const
{
    const std::string_view sv = Find(name);
    if (sv.empty())
        return def;

    int64_t val = 0;
    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), val);
    if (ec != std::errc{})
        return def;

    return val;
}

uint64_t list::Findu64(std::string_view name, uint64_t def) const
{
    const std::string_view sv = Find(name);
    if (sv.empty())
        return def;

    uint64_t val = 0;
    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), val);
    if (ec != std::errc{})
        return def;

    return val;
}

// search for double in list
double list::Findd(std::string_view name, double def) const
{
    const std::string_view sv = Find(name);
    if (sv.empty())
        return def;

    double val = 0;
    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), val);
    if (ec != std::errc{})
        return def;

    return val;
}

std::string_view list::Find(std::string_view name, std::string_view def) const
{
    struct alist_entry* tmp;

#ifdef HAVE_PROTOTYPE_STRCASECMP
    for (tmp = m_First; tmp && (tmp->name_len != name.length() || strncasecmp(V(tmp), name.data(), name.length()));
         tmp = tmp->next)
#elif defined(HAVE_PROTOTYPE__STRICMP) || defined(_MSC_VER)
    for (tmp = m_First; tmp && (tmp->name_len != name.length() || strnicmp(V(tmp), name.data(), name.length()));
         tmp = tmp->next)
#else
    for (tmp = m_First; tmp && (tmp->name_len != name.length() || strncmp(V(tmp), name.data(), name.length())); tmp = tmp->next)
#endif
        ;
    if (!tmp)
        return def;
    return std::string_view(V(tmp) + tmp->name_len + 1, tmp->value_len);
}

void list::Start() const
{
    m_Where = m_First;
}

bool list::Next(std::string_view& name, std::string_view& value) const
{
    char* s;

    if (!m_Where)
        return false;

    name = std::string_view{ (s = V(m_Where)), m_Where->name_len };
    value = std::string_view{ s + m_Where->name_len + 1, m_Where->value_len };

    m_Where = m_Where->next;

    return true;
}

// parse string
bool list::Parse(std::string_view str, const char* delim, char delim2, int onetoone)
{
    bool ote = (onetoone == 0) ? GetCount() == 0 : (onetoone == 1 ? true : false);

    if (!str.length())
        return false;

    somi::strutil::Tokenizer tkz(str, delim);

    while (tkz.nextToken())
    {
        std::string_view token(tkz.getToken()), name, value;

        int vi = static_cast<int>(token.find(delim2));

        if (vi < 0)
        {
            name = token;
        }
        else
        {
            name = token.substr(0, static_cast<size_t>(vi));
            value = token.substr(static_cast<size_t>(vi) + 1);
        }
        Add(name, value, ote);
    }

    return true;
}

struct sort_element
{
    int numval;  // integer sort key
    const char* string;
    struct list::alist_entry* entry;
};

static struct sort_element* sort_elems;

typedef int (*sort_fun)(const void*, const void*);

static int ncomp(const sort_element* a, const sort_element* b)
{
    return b->numval - a->numval;
}

static int scomp(const sort_element* a, const sort_element* b)
{
    return strcmp(a->string, b->string);
}

static int rncomp(const sort_element* a, const sort_element* b)
{
    return a->numval - b->numval;
}

static int rscomp(const sort_element* a, const sort_element* b)
{
    return strcmp(b->string, a->string);
}

// rearrange list into a sorted order
bool list::Sort(int sort_flags)
{
    int count = 0, a;
    struct alist_entry* tmp;
    //
    for (tmp = m_First; tmp; tmp = tmp->next)
        count++;
    // lists of 0 and 1 elements are already sorted :)
    if (count < 2)
        return true;
    sort_elems = reinterpret_cast<struct sort_element*>(malloc(sizeof(sort_element) * static_cast<unsigned int>(count)));
    if (sort_elems == nullptr)
        return false;
    a = 0;
    for (tmp = m_First; tmp; tmp = tmp->next)
    {
        const char *name, *value;
        sort_elems[a].entry = tmp;
        name = V(tmp);
        value = (sort_flags & sort_value) ? name + tmp->name_len + 1 : name;
        if (sort_flags & sort_numeric)
            sort_elems[a].numval = atoi(value);
        else
            sort_elems[a].string = value;
        a++;
    }
    qsort(sort_elems,
        static_cast<unsigned int>(count),
        sizeof(struct sort_element),
        (sort_flags & sort_reverse)
            ? ((sort_flags & sort_numeric) ? reinterpret_cast<sort_fun>(rncomp) : reinterpret_cast<sort_fun>(rscomp))
            : ((sort_flags & sort_numeric) ? reinterpret_cast<sort_fun>(ncomp) : reinterpret_cast<sort_fun>(scomp)));
    m_Where = m_First = sort_elems[0].entry;
    for (a = 0; a < count; a++)
        sort_elems[a].entry->next = (a < (count - 1)) ? sort_elems[a + 1].entry : reinterpret_cast<struct alist_entry*>(NULL);
    free(sort_elems);
    // reset pointer to start of list
    Start();
    return true;
}

// try multiple comma seperated values before default
std::string_view list::MFind(std::string_view names, std::string_view def) const
{
    if (names.data() == nullptr)
        return def;

    somi::strutil::Tokenizer tkz(names, ",");
    while (tkz.nextToken())
    {
        std::string_view ret = Find(tkz.getToken());
        if (ret.data() == nullptr)
            return ret;
    }

    return def;
}

bool list::Read(FILE* f, char delim)
{
    if (!f)
        return false;

    Clear();

    char buf[65536];

    while (fgets(buf, sizeof(buf) - 1, f))
    {
        buf[sizeof(buf) - 1] = 0;

        char* p = strchr(buf, delim);

        if (!p)
        {
            std::string name = buf;

            while (name.length() && (name[name.length() - 1] == '\r' || name[name.length() - 1] == '\n'))
                name.erase(name.length() - 1);

            Add(name, "");
        }
        else if (p == buf)
        {
            std::string value = buf + 1;

            while (value.length() && (value[value.length() - 1] == '\r' || value[value.length() - 1] == '\n'))
                value.erase(value.length() - 1);

            Add("", value);
        }
        else
        {
            std::string name(buf, static_cast<size_t>(p - buf));
            std::string value(p + 1);

            while (value.length() && (value[value.length() - 1] == '\r' || value[value.length() - 1] == '\n'))
                value.erase(value.length() - 1);

            Add(name, value);
        }
    }

    return true;
}

bool list::Write(FILE* f, char delim) const
{
    if (!f)
        return false;

    struct alist_entry *tmp, *next;

    for (tmp = m_First; tmp; tmp = next)
    {
        next = tmp->next;

        char* s = V(tmp);

        fprintf(f, "%s%c%s\n", s, static_cast<int>(delim), (s + tmp->name_len + 1));
    }

    return true;
}

void list::Clear()
{
    struct alist_entry *tmp, *next;
    for (tmp = m_First; tmp; tmp = next)
    {
        next = tmp->next;
        free(tmp);
    }
    m_Where = NULL;
    m_First = NULL;
}

std::string list::ToString(const char* delim) const
{
    std::string res;
    struct alist_entry *tmp, *next;

    for (tmp = m_First; tmp; tmp = next)
    {
        next = tmp->next;

        char* s = V(tmp);
        if (res.length())
            res += delim;
        res += s;
        res += "=";
        res += (s + tmp->name_len + 1);
    }

    return res;
}

list& list::operator=(const list& that)
{
    struct alist_entry *tmp, *next;

    Clear();

    for (tmp = that.m_First; tmp; tmp = next)
    {
        next = tmp->next;

        char* s = V(tmp);
        Add(s, (s + tmp->name_len + 1), true);
    }
    return *this;
}

list& list::operator+=(const list& that)
{
    struct alist_entry *tmp, *next;

    for (tmp = that.m_First; tmp; tmp = next)
    {
        next = tmp->next;

        char* s = V(tmp);
        Add(s, (s + tmp->name_len + 1));
    }
    return *this;
}

// how many elements are in list?
size_t list::GetCount(void) const
{
    size_t num = 0;
    const struct alist_entry* tmp;
    // count them
    for (tmp = m_First; tmp; tmp = tmp->next)
        num++;

    return num;
}

void list::Slurp(list& old_list)
{
    // remove our old contents
    Clear();
    m_Where = old_list.m_Where;
    m_First = old_list.m_First;
    old_list.m_First = old_list.m_Where = NULL;
}

void list::Reverse()
{
    struct alist_entry* ptr = m_First;

    m_First = NULL;

    while (ptr)
    {
        struct alist_entry* next_ptr = ptr->next;
        ptr->next = m_First;
        m_First = ptr;
        ptr = next_ptr;
    }
    m_Where = m_First;
}

}