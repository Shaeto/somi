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
#include <somi/utils/strutil.h>
#include <stdio.h>
#include <cctype>
#include <algorithm>
#include <numeric>
#include <cstdarg>
#include <bit>
#include <cstdlib>
#include <iomanip>
#include <iterator>
#include <list>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace somi
{

namespace strutil
{

std::string& format(std::string& str, size_t size, const char* fmt, ...)
{
    if (!size)
        return str;

    str.reserve(size + 1);
    str.resize(size);

    va_list ap;
    va_start(ap, fmt);
    int res_size = std::vsnprintf(str.data(), str.capacity(), fmt, ap);
    va_end(ap);

    if (res_size <= 0)
    {
        str.clear();
    }
    else
        str.resize(std::min(static_cast<size_t>(res_size), str.capacity() - 1));

    return str;
}

using namespace std;

string trimLeft(const string& str)
{
    auto i = str.begin();
    for (; i != str.end(); ++i)
    {
        if (!isspace(*i))
            break;
    }

    if (i == str.end())
        return "";

    return std::string(i, str.end());
}

string trimRight(const string& str)
{
    auto i = str.begin(), j = std::prev(str.end());
    for (; j != i; --j)
    {
        if (!isspace(*j))
            break;
    }

    return std::string(i, j + 1);
}

string trim(const string& str)
{
    auto i = str.begin();
    for (; i != str.end(); ++i)
    {
        if (!isspace(*i))
            break;
    }

    if (i == str.end())
        return "";

    auto j = std::prev(str.end());
    for (; j != i; --j)
    {
        if (!isspace(*j))
            break;
    }

    return std::string(i, j + 1);
}

std::string& trim(std::string& str)
{
    size_t pos = str.find_last_not_of(' ');
    if (pos != std::string::npos)
    {
        str.erase(pos + 1);
        pos = str.find_first_not_of(' ');
        if (pos != std::string::npos)
            str.erase(0, pos);
    }
    else
        str.clear();

    return str;
}

std::string_view trim_sv(std::string_view sv)
{
    auto i = sv.begin();
    for (; i != sv.end(); ++i)
    {
        if (!isspace(*i))
            break;
    }

    if (i == sv.end())
        return std::string_view();

    auto j = std::prev(sv.end());
    for (; j != i; --j)
    {
        if (!isspace(*j))
            break;
    }

    return std::string_view(i, j + 1);
}

string toLower(const string& str)
{
    string t = str;
    std::transform(t.begin(),
        t.end(),
        t.begin(),
        [](char c) -> char
        {
            return static_cast<char>(std::tolower(c));
        });
    return t;
}

string toUpper(const string& str)
{
    string t = str;
    std::transform(t.begin(),
        t.end(),
        t.begin(),
        [](char c) -> char
        {
            return static_cast<char>(std::toupper(c));
        });
    return t;
}

string repeat(char c, int n)
{
    ostringstream s;
    s << setw(n) << setfill(c) << "";
    return s.str();
}

string repeat(const string& str, int n)
{
    string s;
    for (int i = 0; i < n; i++)
    {
        s += str;
    }
    return s;
}

bool startsWith(const string& str, const string& substr)
{
    return str.find(substr) == 0;
}

bool endsWith(const string& str, const string& substr)
{
    return str.rfind(substr) == (str.length() - substr.length());
}

bool equalsIgnoreCase(const string& str1, const string& str2)
{
    return toLower(str1) == toLower(str2);
}

template<bool>
bool parseString(const std::string& str)
{
    bool value;
    std::istringstream iss(str);
    iss >> boolalpha >> value;
    return value;
}

string toString(const bool& value)
{
    ostringstream oss;
    oss << boolalpha << value;
    return oss.str();
}

vector<string> split(std::string_view str, std::string_view delimiters)
{
    vector<string> ss;

    Tokenizer tokenizer(str, delimiters);
    while (tokenizer.nextToken())
    {
        ss.emplace_back(tokenizer.getToken());
    }

    return ss;
}

vector<string_view> split_sv(std::string_view str, std::string_view delimiters)
{
    vector<string_view> ss;

    Tokenizer tokenizer(str, delimiters);
    while (tokenizer.nextToken())
    {
        ss.push_back(tokenizer.getToken());
    }

    return ss;
}

std::string join(std::string_view delim, const std::list<std::string>& list)
{
    std::string res;

    if (list.size() == 0)
        return res;

    size_t size = std::accumulate(list.begin(),
        list.end(),
        std::size_t{ 0 },
        [&delim](auto a, const auto& b) -> auto
        {
            return a + b.length() + delim.length();
        });

    bool first = true;
    res.reserve(size);

    for (const auto& s : list)
    {
        if (!first)
        {
            res += delim;
        }
        else
            first = false;
        res += s;
    }

    return res;
}

std::string join(std::string_view delim, const std::vector<std::string>& list)
{
    std::string res;

    if (list.size() == 0)
        return res;

    size_t size = std::accumulate(list.begin(),
        list.end(),
        std::size_t{ 0 },
        [&delim](auto a, const auto& b) -> auto
        {
            return a + b.length() + delim.length();
        });

    bool first = true;
    res.reserve(size);
    for (const auto& s : list)
    {
        if (!first)
        {
            res += delim;
        }
        else
            first = false;
        res += s;
    }

    return res;
}

std::string join(std::string_view delim, const std::vector<std::string_view>& list)
{
    std::string res;

    if (list.size() == 0)
        return res;

    size_t size = std::accumulate(list.begin(),
        list.end(),
        std::size_t{ 0 },
        [&delim](auto a, const auto& b) -> auto
        {
            return a + b.length() + delim.length();
        });

    bool first = true;
    res.reserve(size);
    for (const auto& s : list)
    {
        if (!first)
        {
            res += delim;
        }
        else
            first = false;
        res += s;
    }

    return res;
}

void replaceAll(std::string& str, const std::string& from, const std::string& to)
{
    if (from.empty())
    {
        return;
    }
    size_t start_pos = 0;
    while ((start_pos = str.find(from, start_pos)) != std::string::npos)
    {
        str.replace(start_pos, from.length(), to);
        start_pos += to.length();
    }
}

}

namespace strutil
{

const string_view Tokenizer::DEFAULT_DELIMITERS(" \t\n\r");

Tokenizer::Tokenizer(std::string_view str) : m_Offset(0), m_String(str), m_Delimiters(DEFAULT_DELIMITERS), m_bLastDelimiter(0)
{
}

Tokenizer::Tokenizer(std::string_view str, std::string_view delimiters)
: m_Offset(0)
, m_String(str)
, m_Delimiters(delimiters)
, m_bLastDelimiter(0)
{
}

bool Tokenizer::nextToken(bool skipEscaped)
{
    return nextToken(m_Delimiters, skipEscaped);
}

bool Tokenizer::nextToken(std::string_view delimiters, bool skipEscaped)
{
    size_t i = 0;
    size_t len = m_String.length();

    if (m_Offset > len)
        return false;

    if (m_Offset == len)
    {
        m_Token = std::string_view();
        m_Offset++;
        return m_bLastDelimiter;
    }

    while ((m_Offset + i) < len)
    {
        char c = m_String[m_Offset + i];

        if (skipEscaped && c == '\\')
        {
            i += 2;
            continue;
        }

        if (delimiters.find_first_of(c) != string_view::npos)
        {
            m_bLastDelimiter = true;
            break;
        }

        i++;
    }

    if ((m_Offset + i) >= len)
        i = len - m_Offset;

    m_Token = m_String.substr(m_Offset, i);
    m_Offset += i + 1;

    return true;
}

std::string_view Tokenizer::getToken() const
{
    return m_Token;
}

void Tokenizer::reset()
{
    m_Offset = 0;
    m_bLastDelimiter = false;
}

}

namespace strutil
{

std::string unescape(const std::string& s)
{
    std::string result;
    result.reserve(s.length());

    for (size_t i = 0; i < s.length(); ++i)
    {
        if (s[i] == '\\' && (i + 1) < s.length())
        {
            // Обработка экранированного символа
            char sc = s[++i];
            if (sc >= '0' && sc <= '7')
            {
                // \nnn (where n is 0–7)
                int code = sc - '0';
                size_t n = i + 1, j = 1;
                for (; (j < 3) && (n < s.length()) && (s[n] >= '0' && s[n] <= '7'); ++j, ++n)
                {
                    code = code * 8 + (s[n] - '0');
                }
                if (j == 3 || (j == 1 && code == 0))
                {
                    i = n - 1;
                    result += static_cast<char>(code);
                }
                else
                {
                    // Если последовательность неизвестна, оставляем слэш
                    result += '\\';
                    result += sc;
                }
                continue;
            }
            switch (sc)
            {
                case 'n':
                    result += '\n';
                    break;
                case 't':
                    result += '\t';
                    break;
                case 'r':
                    result += '\r';
                    break;
                case '\\':
                    result += '\\';
                    break;
                case '\"':
                    result += '\"';
                    break;
                case '\'':
                    result += '\'';
                    break;
                case 'u':
                {
                    // \unnnn for 4-digit Unicode hex values
                    int code = 0;
                    size_t n = i + 1, j = 0;
                    for (; (j < 4) && (n < s.length()); ++j, ++n)
                    {
                        if (s[n] >= '0' && s[n] <= '9')
                        {
                            code = code * 16 + s[n] - '0';
                        }
                        else if (s[n] >= 'a' && s[n] <= 'f')
                        {
                            code = code * 16 + 10 + (s[n] - 'a');
                        }
                        else if (s[n] >= 'A' && s[n] <= 'F')
                        {
                            code = code * 16 + 10 + (s[n] - 'A');
                        }
                        else
                            break;
                    }
                    if (j == 4)
                    {
                        i = n - 1;
                        if constexpr (std::endian::native == std::endian::little)
                        {
                            // сохраняем как UTF16-LE
                            result += static_cast<char>(code);
                            result += static_cast<char>(code >> 8);
                        }
                        else
                        {
                            // сохраняем как UTF16-BE
                            result += static_cast<char>(code >> 8);
                            result += static_cast<char>(code);
                        }
                    }
                    else
                    {
                        result += "\\u";
                    }
                }
                break;
                default:
                    // Если последовательность неизвестна, оставляем слэш
                    result += '\\';
                    result += sc;
                    break;
            }
        }
        else
        {
            result += s[i];
        }
    }
    return result;
}

std::string json_quoted_string(std::string_view str, bool add_quote)
{
    char buf[32];
    std::string s;

    size_t len = str.length();
    const char* str_ = str.data();

    s.reserve(len + 32);
    if (add_quote)
        s += '"';

    while (len != 0)
    {
        switch (*str_)
        {
            case '"':
                s.append("\\\"", 2);
                break;

            case '\\':
                s.append("\\\\", 2);
                break;

            case '\b':
                s.append("\\b", 2);
                break;

            case '\f':
                s.append("\\f", 2);
                break;

            case '\n':
                s.append("\\n", 2);
                break;

            case '\r':
                s.append("\\r", 2);
                break;

            case '\t':
                s.append("\\t", 2);
                break;

            default:
                if ((*str_ > 0 && *str_ < 32) || *str_ == 127)  // ASCII control characters (NUL is not supported)
                {
                    int r_ = snprintf(buf, sizeof(buf) - 1, "\\u%04X", static_cast<unsigned>(*str_));
                    if (r_ <= 0)
                        throw std::runtime_error("snprintf failed");

                    s.append(buf, static_cast<unsigned int>(r_));
                }
                else
                {
                    s += *str_;
                }
                break;
        }
        str_++;
        len--;
    }

    if (add_quote)
        s += '"';

    return s;
}

/*******************
 *    Convert a date YYYYMMDD in a long
 */

long DB_DateToLong(const std::string& date)
{
    if (!date.length())
        return 0;

    return DB_DateToLong(date.c_str());
}

long DB_DateToLong(const char* date)
{
    char year[5];
    char month[3];
    char day[3];

    strncpy(year, date, 4);
    year[4] = '\0';
    strncpy(month, date + 4, 2);
    month[2] = '\0';
    strncpy(day, date + 6, 2);
    day[2] = '\0';

    return ((atol(year) * 10000) + (atol(month) * 100) + atol(day));
}

/*******************
 *    Convert a time in a double
 */

double DB_TimeToDouble(const std::string& thetime)
{
    if (!thetime.length())
        return 0.0;

    return DB_TimeToDouble(thetime.c_str());
}

double DB_TimeToDouble(const char* thetime)
{
    char t[20];
    char tmp[4];
    double result = 0.;
    char* pc;

    /*** Get fractionnal part if exists
     **/

    strncpy(t, thetime, sizeof(t) - 1);
    t[19] = 0;
    if ((pc = strchr(t, '.')) != NULL)
    {
        double f;

        *pc = '\0';
        for (pc++, f = 1.; (*pc) && (isdigit(*pc)); pc++)
        {
            f /= 10.;
            result += (*pc - '0') * f;
        }
    }

    /*** Add default values (mm ss) if necessary
     **/

    strncat(t, "0000", sizeof(t) - 1 - strlen(t));
    t[6] = '\0';

    /*** Get Hours, Minutes and Seconds
     **/
    strncpy(tmp, t, 2);
    tmp[3] = '\0';
    result += 3600. * atof(tmp);

    strncpy(tmp, t + 2, 2);
    tmp[3] = '\0';
    result += 60. * atof(tmp);

    strncpy(tmp, t + 4, 2);
    tmp[3] = '\0';
    result += atof(tmp);

    return result;
}


/************
**      Try to match Two Dates
**      The first one is the "model", the second one an element
**      Returns true if matching is ok, else returns false
*/

int DB_MatchDate(const std::string& mod, const std::string& elt)
{
    /*** Get elt and model data in strings
     **/
    std::string date = DB_RemoveSpaces(elt);
    std::string modl = DB_RemoveSpaces(mod);

    /*** If no '-' in date
    *** return strict comparison result
    **/

    size_t dpos = modl.find_first_of('-');

    if (dpos == std::string::npos)
        return DB_DateToLong(date) == DB_DateToLong(modl);

    modl[dpos] = '\0';

    /*** If first char is -
     **/

    if (dpos == 0)
    {
        return DB_DateToLong(date) <= DB_DateToLong(&modl[1]);
    }

    /*** If last char is -
     **/

    else if (dpos == (modl.length() - 1))
    {
        return DB_DateToLong(date) >= DB_DateToLong(modl);
    }
    else
    {
        long d;

        d = DB_DateToLong(date.c_str());

        return (d >= DB_DateToLong(modl)) && (d <= DB_DateToLong(&modl[dpos + 1]));
    }
}

/************
**      Try to match Two Times
**      The first one is the "model", the second one an element
**      Returns true if matching is ok, else returns false
*/

int DB_MatchTime(const std::string& mod, const std::string& elt)
{
    /*** Get elt and model data in strings
     **/

    std::string aTime = DB_RemoveSpaces(elt);
    std::string modl = DB_RemoveSpaces(mod);

    /*** If no '-' in time
    *** return strict comparison result
    **/

    size_t dpos = modl.find_first_of('-');

    if (dpos == std::string::npos)
        return DB_TimeToDouble(aTime) == DB_TimeToDouble(modl);

    modl[dpos] = '\0';

    /*** If first char is -
     **/

    if (dpos == 0)
    {
        return DB_TimeToDouble(aTime) <= DB_TimeToDouble(modl.substr(1));
    }

    /*** If last char is -
     **/

    else if (dpos == (modl.length() - 1))
    {
        return DB_TimeToDouble(aTime) >= DB_TimeToDouble(modl);
    }
    else
    {
        double t;

        t = DB_TimeToDouble(aTime);

        return (t >= DB_TimeToDouble(modl)) && (t <= DB_TimeToDouble(modl.substr(dpos + 1)));
    }
}

/*******************
 *    Remove spaces in a string
 */

std::string DB_RemoveSpaces(const std::string& str)
{
    std::string s;

    size_t pos1 = str.find_first_not_of(' ');
    if (pos1 != std::string::npos)
    {
        size_t pos2 = str.find_last_not_of(' ');

        s.append(str, pos1, pos2 - pos1 + 1);
    }

    return s;
}

bool matchFilterNameValue(const std::string& name, const std::string& pattern)
{
    if (!pattern.length() || pattern == "*")
        // allow ? mb not, TODO: clarify this situation
        return true;

    if (pattern[0] == '!')
    {
        if (name.length() != (pattern.length() - 1))
            return true;

        return strcmp(name.c_str(), pattern.c_str() + 1) != 0;
    }

    return name == pattern;
}

}
}