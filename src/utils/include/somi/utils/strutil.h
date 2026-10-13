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

#ifndef NSSOMI_STRUTIL_H
#define NSSOMI_STRUTIL_H

#include <string>
#include <vector>
#include <list>
#include <sstream>
#include <iomanip>
#include <functional>

#include <dcmtk/ofstd/ofstring.h>

// declaration
namespace somi
{

namespace strutil
{

std::string& format(std::string& str, size_t size, const char* fmt, ...) __attribute__((format(printf, 3, 4)));

std::string trimLeft(const std::string& str);
std::string trimRight(const std::string& str);
std::string trim(const std::string& str);
std::string& trim(std::string& str);
std::string_view trim_sv(std::string_view sv);

std::string toLower(const std::string& str);
std::string toUpper(const std::string& str);

std::string repeat(char c, int n);
std::string repeat(const std::string& str, int n);

bool startsWith(const std::string& str, const std::string& substr);
bool endsWith(const std::string& str, const std::string& substr);
bool equalsIgnoreCase(const std::string& str1, const std::string& str2);

template<class T>
T parseString(const std::string& str);
template<class T>
T parseHexString(const std::string& str);
template<bool>
bool parseString(const std::string& str);

template<class T>
std::string toString(const T& value);
template<class T>
std::string toHexString(const T& value, int width = 0);
std::string toString(const bool& value);

std::vector<std::string> split(std::string_view str, std::string_view delimiters);
std::vector<std::string_view> split_sv(std::string_view str, std::string_view delimiters);

std::string join(std::string_view delim, const std::list<std::string>& list);
std::string join(std::string_view delim, const std::vector<std::string>& list);
std::string join(std::string_view delim, const std::vector<std::string_view>& list);

template<typename T>
std::string joinT(std::string_view delim, const std::vector<T>& list, const std::function<std::string(const T&)>& formatter)
{
    std::string res;

    if (formatter == nullptr)
        return res;

    bool first = true;
    // положимся на случай
    res.reserve(256);
    for (const auto& s : list)
    {
        if (!first)
        {
            res += delim;
        }
        else
            first = false;
        res += formatter(s);
    }

    return res;
}

// Tokenizer class

class Tokenizer
{
public:
    static const std::string_view DEFAULT_DELIMITERS;
    Tokenizer(std::string_view str);
    Tokenizer(std::string_view str, std::string_view delimiters);

    bool nextToken(bool skipEscaped = false);
    bool nextToken(std::string_view delimiters, bool skipEscaped = false);
    std::string_view getToken() const;

    /**
     * to reset the tokenizer. After reset it, the tokenizer can get
     * the tokens from the first token.
     */
    void reset();

protected:
    size_t m_Offset;
    std::string_view m_String;
    std::string_view m_Token;
    std::string_view m_Delimiters;
    bool m_bLastDelimiter;
};

constexpr std::size_t cstrlen(const char* s)
{
    std::size_t len = 0;
    while (s[len] != '\0')
    {
        ++len;
    }
    return len;
}

}
}

// implementation of template functions
namespace somi
{

namespace strutil
{

template<class T>
T parseString(const std::string& str)
{
    T value;
    std::istringstream iss(str);
    iss >> value;
    return value;
}

template<class T>
T parseHexString(const std::string& str)
{
    T value;
    std::istringstream iss(str);
    iss >> std::hex >> value;
    return value;
}

template<class T>
std::string toString(const T& value)
{
    std::ostringstream oss;
    oss << value;
    return oss.str();
}

template<class T>
std::string toHexString(const T& value, int width)
{
    std::ostringstream oss;
    oss << std::hex;
    if (width > 0)
    {
        oss << std::setw(width) << std::setfill('0');
    }
    oss << value;
    return oss.str();
}

void replaceAll(std::string& str, const std::string& from, const std::string& to);

}
}

namespace somi
{

namespace strutil
{

// замена основных ESC-последовательностей на соответствующие им символы
std::string unescape(const std::string& s);

std::string json_quoted_string(std::string_view str, bool add_quote = true);

// Remove spaces in a string
std::string DB_RemoveSpaces(const std::string& str);

// Convert a date YYYYMMDD in a long
long DB_DateToLong(const char* date);
long DB_DateToLong(const std::string& date);

// Convert a time in a double
double DB_TimeToDouble(const char* thetime);
double DB_TimeToDouble(const std::string& thetime);

int DB_MatchTime(const std::string& mod, const std::string& elt);
int DB_MatchDate(const std::string& mod, const std::string& elt);

// simple match name with pattern, allow '!' prefix for reverse match
bool matchFilterNameValue(const std::string& name, const std::string& pattern);

}
}
#endif