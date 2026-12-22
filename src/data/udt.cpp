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

#include <somi/data/udt.h>
#include <somi/documents/urn.h>
#include <somi/documents/registry.h>
#include <somi/utils/utils.h>
#include <somi/crypto/digest.h>
#include <ctype.h>
#include <stdlib.h>
#include <somi/documents/data.h>
#include <somi/documents/document.h>
#include <somi/documents/meta.h>
#include <somi/documents/storage.h>
#include <stdexcept>
#include <algorithm>
#include <numeric>
#include <string>
#include <stack>
#include <exception>
#include <istream>
#include <iterator>

// выключаем для GCC из за ложного срабатывания
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif

#include <regex>

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace somi
{

namespace data
{

// simple and effective CSV parser, does not support line breaks in quoted fields
class MiniCSVParser
{
    enum PARSER_STATE
    {
        FIELD_BEGIN,
        QUOTE_BEGIN
    };

public:
    MiniCSVParser(char delimiter = ';')
    {
        m_delimiter = delimiter;
        BOTH_DELIM += m_delimiter;
        BOTH_DELIM += '"';
        SINGLE_DELIM += m_delimiter;
        QUOTE_DELIM += '"';
    }

    // parse delimited line to list of fields
    size_t feed(const std::string& line)
    {
        m_row.clear();

        size_t pos = 0;
        std::string s;

        PARSER_STATE state = FIELD_BEGIN;

        s.reserve(64);
        while (pos < line.length())
        {
            size_t i;
            switch (state)
            {
                case FIELD_BEGIN:
                    // beginning, we are looking for delimiter or start of quoted string
                    i = line.find_first_of(BOTH_DELIM, pos);
                    // nothing, push current characters from current position to end and return
                    if (i == std::string::npos)
                    {
                        size_t len = line.length() - pos;
                        m_row.push_back(line.substr(pos, len));
                        return m_row.size();
                    }
                    // found quote, skip it and switch to new mode
                    // we skip ALL characters found before quote mark
                    if (line[i] == '"')
                    {
                        pos = i + 1;
                        state = QUOTE_BEGIN;
                        s.clear();
                    }
                    else
                    {
                        // found delimiter, push current selection and switch to next column
                        size_t len = i - pos;
                        m_row.push_back(line.substr(pos, len));
                        pos = i + 1;
                    }
                    break;
                case QUOTE_BEGIN:
                    // look for the next quote
                    i = line.find_first_of(QUOTE_DELIM, pos);
                    // nothing, push current content of quoted field and return
                    if (i == std::string::npos)
                    {
                        size_t len = line.length() - pos;
                        m_row.push_back(s + line.substr(pos, len));
                        return m_row.size();
                    }

                    // check for double quote
                    if (line.length() > (i + 1) && line[i + 1] == '"')
                    {
                        // found double quote, skip one, save selection
                        size_t len = i - pos;
                        if (len > 0)
                            s += line.substr(pos, len);
                        s += '"';
                        pos = i + 2;
                        continue;
                    }
                    // single quote - end of quoted string, push content of quoted string to result
                    size_t len = i - pos;
                    m_row.push_back(s + line.substr(pos, len));
                    pos = i + 1;
                    // try to detect begin of the next delimiter
                    if (line[pos] == m_delimiter)
                    {
                        // fast check, found, switch to simple field mode
                        pos++;
                        state = FIELD_BEGIN;
                    }
                    else
                    {
                        // slow find
                        i = line.find_first_of(SINGLE_DELIM, pos);
                        if (i != std::string::npos)
                        {
                            // found, switch to simple field mode
                            pos = i + 1;
                            state = FIELD_BEGIN;
                        }
                        else
                        {
                            // not found, may be corrupted csv, skip trailing characters, exit from parser
                            pos = line.length();
                        }
                    }
                    break;
            }
        }
        if (line.length())
        {
            if (s.length())
            {
                m_row.push_back(s);
            }
            else
            {
                if (state == FIELD_BEGIN)
                    m_row.push_back("");
            }
        }
        return m_row.size();
    }

    // return (move) results out of the class
    std::vector<std::string>&& take()
    {
        return std::move(m_row);
    }

protected:
private:
    char m_delimiter;
    std::string BOTH_DELIM, SINGLE_DELIM, QUOTE_DELIM;
    std::vector<std::string> m_row;
};

UserDefinedTable::UserDefinedTable(const somi::document::Document& document) : m_urn{ document.meta().urn() }
{
    m_last_time_validated = getUpTimeSeconds();


    if (load(document))
    {
        m_document_timestamp = document.meta().updated();
    }
    else
        m_document_timestamp = 0;
}

std::vector<std::string> UserDefinedTable::columns() const
{
    return m_data.size() ? m_data[0] : std::vector<std::string>{};
}

std::string UserDefinedTable::digest() const
{
    if (m_digest.length())
        return m_digest;

    somi::crypto::DigestSHA1 d;

    for (auto i = m_data.begin(); i != m_data.end(); i++)
    {
        for (auto j = (*i).begin(); j != (*i).end(); j++)
        {
            d.update(reinterpret_cast<const unsigned char*>((*j).c_str()), (*j).length());
        }
    }
    m_digest = d.digest();

    return m_digest;
}

// private memory stream
struct _membuf : std::streambuf
{
    _membuf(char* _begin, char* _end) : begin(_begin), end(_end)
    {
        this->setg(_begin, _begin, _end);
    }

    virtual pos_type seekoff(
        off_type off, std::ios_base::seekdir dir, [[maybe_unused]] std::ios_base::openmode which = std::ios_base::in) override
    {
        if (dir == std::ios_base::cur)
            gbump(static_cast<int>(off));
        else if (dir == std::ios_base::end)
            setg(begin, end + off, end);
        else if (dir == std::ios_base::beg)
            setg(begin, begin + off, end);

        return gptr() - eback();
    }

    virtual pos_type seekpos(std::streampos pos, std::ios_base::openmode mode) override
    {
        return seekoff(pos - pos_type(off_type(0)), std::ios_base::beg, mode);
    }

    char *begin, *end;
};

struct _imemstream : virtual _membuf, std::istream
{
    _imemstream(char* _begin, char* _end) : _membuf(_begin, _end), std::istream(static_cast<std::streambuf*>(this))
    {
    }
};

bool UserDefinedTable::load(const somi::document::Document& document)
{
    m_digest = "";
    m_data.clear();
    m_cache.clear();

    if (document.size() == 0)
    {
        return true;
    }

    if (!document.data())
    {
        return false;
    }
    _imemstream input(reinterpret_cast<char*>(const_cast<unsigned char*>(&document.data()->data().front())),
        reinterpret_cast<char*>(const_cast<unsigned char*>(&document.data()->data().back())));

    std::string line;

    int max_num_test_lines = 3;
    std::vector<std::string> local_pool;
    while (max_num_test_lines-- && std::getline(input, line))
    {
        if (line.length() && line[line.length() - 1] == '\r')
        {
            line.pop_back();
        }

        local_pool.push_back(line);
    }

    char delimiter = ';';
    {
        // delimiter auto detection
        // try to parse first NN (3 for now) lines and verify number of columns
        std::vector<std::pair<char, size_t>> delimiters = { { ';', 0 }, { ',', 0 } };

        for (auto& i_delim : delimiters)
        {
            MiniCSVParser test_parser(i_delim.first);

            std::vector<size_t> p_nums;

            std::transform(local_pool.cbegin(),
                local_pool.cend(),
                std::back_inserter(p_nums),
                [&test_parser](const auto& test_line)
                {
                    return test_parser.feed(test_line);
                });

            size_t p_size = std::accumulate(p_nums.cbegin(), p_nums.cend(), static_cast<size_t>(0));
            if (p_size > 0)
            {
                i_delim.second = p_size;
            }
        }

        // select delimiter with the best results
        char new_delimiter = 0;
        size_t max_columns = 0;
        for (const auto& i_delim : delimiters)
        {
            if (i_delim.second > max_columns)
            {
                max_columns = i_delim.second;
                new_delimiter = i_delim.first;
            }
        }
        if (new_delimiter)
            delimiter = new_delimiter;
    }

    // somiVLOG_DEBUG("Parsing UDT document %s, using delimiter \"%c\"", document.meta().urn().c_str(), delimiter);

    MiniCSVParser parser(delimiter);

    for (const auto& test_line : local_pool)
    {
        if (parser.feed(test_line))
        {
            m_data.push_back(parser.take());
        }
    }

    while (std::getline(input, line))
    {
        if (line.length() && line[line.length() - 1] == '\r')
        {
            line.pop_back();
        }
        if (parser.feed(line))
        {
            m_data.push_back(parser.take());
        }
    }

    return true;
}

enum udt_item_category
{
    udt_value = 0,
    udt_regex,
    udt_first_op,
    udt_or,
    udt_and,
    udt_ne,
    udt_ne_icase,
    udt_eq,
    udt_eq_icase,
    udt_like,
    udt_nlike,
    udt_last_op,
    udt_lb,
    udt_rb
};

static bool getUDTItemCategory(const std::string& item, std::string& norm_item, unsigned int& category)
{
    if (item.length() == 0)
        return false;

    if (item[0] == '\'' || item[0] == '$')
    {
        category = udt_value;
        norm_item = item;
    }
    else if (item[0] == '/')
    {
        category = udt_regex;
        norm_item = item;
    }
    else
    {
        if (item == "(")
        {
            category = udt_lb;
            norm_item = item;
        }
        else if (item == ")")
        {
            category = udt_rb;
            norm_item = item;
        }
        else if (item == "==")
        {
            category = udt_eq;
            norm_item = item;
        }
        else if (item == "==~")
        {
            category = udt_eq_icase;
            norm_item = item;
        }
        else if (item == "=~")
        {
            category = udt_like;
            norm_item = item;
        }
        else if (item == "!=")
        {
            category = udt_ne;
            norm_item = item;
        }
        else if (item == "!=~")
        {
            category = udt_ne_icase;
            norm_item = item;
        }
        else if (item == "!~")
        {
            category = udt_nlike;
            norm_item = item;
        }
        else
        {
            std::string iu = item;
            std::transform(iu.begin(), iu.end(), iu.begin(), ::toupper);

            if (iu == "AND")
            {
                category = udt_and;
            }
            else if (iu == "OR")
            {
                category = udt_or;
            }
            else
                return false;

            norm_item = iu;
        }
    }

    return true;
}

static bool getUDTExpressionItem(const std::string& query, unsigned int& pos, std::string& item)
{
    item = "";

    while (pos < query.length() && isspace(query[pos]))
        pos++;

    if (pos >= query.length())
        return false;

    if (query[pos] == '\'')
    {
        int seq_started = 0;
        do
        {
            char last_char = query[pos];
            item += last_char;
            if (seq_started)
            {
                seq_started = 0;
            }
            else if (last_char == '\\')
            {
                // esc seq is started
                seq_started = 1;
            }
            pos++;
        } while (pos < query.length() && (seq_started || query[pos] != '\''));
        pos++;
        item += '\'';
    }
    else if (query[pos] == '$')
    {
        do
        {
            item += query[pos];
            pos++;
        } while (pos < query.length() && isdigit(query[pos]));
    }
    else if (query[pos] == '/')
    {
        int seq_started = 0;
        do
        {
            char last_char = query[pos];
            item += last_char;
            if (seq_started)
            {
                seq_started = 0;
            }
            else if (last_char == '\\')
            {
                // esc seq is started
                seq_started = 1;
            }
            pos++;
        } while (pos < query.length() && (seq_started || query[pos] != '/'));
        pos++;
        item += '/';
        while (pos < query.length() && query[pos] == 'i')
        {
            item += query[pos];
            pos++;
        }
    }
    else if (query[pos] == '=' || query[pos] == '!')
    {
        do
        {
            item += query[pos];
            pos++;
        } while (pos < query.length() && (query[pos] == '=' || query[pos] == '!' || query[pos] == '~'));
    }
    else
    {
        do
        {
            item += query[pos];
            pos++;
        } while (pos < query.length() && !isspace(query[pos]));
    }

    return item.length() > 0;
}

static bool isOperator(unsigned int category)
{
    return category > udt_first_op && category < udt_last_op;
}

static unsigned precedenceOf(unsigned int category)
{
    return category;
}

static const char* toIntOperator(unsigned int category)
{
    switch (category)
    {
        case udt_or:
            return "OR";
        case udt_and:
            return "AND";
        case udt_eq:
            return "==";
        case udt_eq_icase:
            return "==~";
        case udt_ne:
            return "!=";
        case udt_ne_icase:
            return "!=~";
        case udt_like:
            return "LK";
        case udt_nlike:
            return "NL";
        default:
            return ".";
    }
    return ".";
}

std::vector<std::vector<std::string>> UserDefinedTable::query(const std::string& query) const
{
    std::vector<std::vector<std::string>> r;

    if (query.length())
    {
        auto cache_it = m_cache.find(query);

        if (cache_it != m_cache.end())
        {
            size_t data_size = m_data.size();
            for (auto n : cache_it->second.rows)
            {
                if (n < data_size)
                    r.push_back(m_data[n]);
            }
            cache_it->second.access_ms = getUpTimeSeconds();
            return r;
        }

        std::vector<std::string> result;
        std::stack<unsigned int> operators;
        deUDT_Cache_Data cache_data;

        unsigned int pos = 0;
        std::string item;

        bool expectingOperator = false;

        while (getUDTExpressionItem(query, pos, item))
        {
            unsigned int category;
            std::string norm_item;

            if (getUDTItemCategory(item, norm_item, category))
            {
                if (isOperator(category))
                {
                    // it is operator
                    if (!expectingOperator)
                    {
                        throw std::runtime_error(std::string("Unexpected operator: ") + norm_item);
                    }
                    while (!operators.empty() && isOperator(operators.top())
                        && precedenceOf(operators.top()) >= precedenceOf(category))
                    {
                        result.push_back(toIntOperator(operators.top()));
                        operators.pop();
                    }

                    operators.push(category);

                    expectingOperator = false;
                }
                else if (category == udt_lb)
                {
                    /* We had better not have been expecting an operator here! */
                    if (expectingOperator)
                        throw std::runtime_error("Expected operator, found (.");
                    operators.push(category);
                }
                else if (category == udt_rb)
                {
                    /* This should appear after parsing a number, which would be when an
                     * operator is expected.
                     */
                    if (!expectingOperator)
                        throw std::runtime_error("Expected value, found ).");

                    /* Keep moving tokens over from the operator stack to the result until
                     * we find a matching open parenthesis.  If we run out of tokens, then
                     * there must be a syntax error.
                     */
                    while (!operators.empty() && operators.top() != udt_lb)
                    {
                        result.push_back(toIntOperator(operators.top()));
                        operators.pop();
                    }

                    /* We've now moved everything, so check whether we found a matching open
                     * parenthesis.
                     */
                    if (operators.empty())
                        throw std::runtime_error("Imbalanced parentheses.");

                    /* Remove the parenthesis we matched. */
                    operators.pop();

                    /* We are now expecting an operator, since we just read a value. */
                    expectingOperator = true;
                }
                /* Case 4: Found string, variable or regular expression */
                else
                {
                    /* If we're expecting an operator, we're very disappointed. */
                    if (expectingOperator)
                        throw std::runtime_error(std::string("Expecting operator, found ") + norm_item);

                    /* Shift the number, then say we're looking for an operator. */
                    result.push_back(norm_item);
                    expectingOperator = true;
                }
            }
            else
                throw std::runtime_error(std::string("Unrecognized string ") + item);
        }

        /* At this point we've parsed everything.  We should be expecting an
         * operator, since the last thing we read should have been a value.
         */
        if (!expectingOperator)
            throw std::runtime_error("Expected value, didn't find one.");

        /* Keep shifting all the operators back off the operator stack onto the end
         * of the input.  If we find an open parenthesis, then the input is
         * malformed.
         */
        while (!operators.empty())
        {
            if (operators.top() == udt_lb)
                throw std::runtime_error("Imbalanced parentheses.");
            result.push_back(toIntOperator(operators.top()));
            operators.pop();
        }

        bool matched = false;
#if 0
        for (auto i = result.begin(); i != result.end(); i++)
        {
            fprintf(stderr, "%s ", (*i).c_str());
        }
        fprintf(stderr, "\n");
#endif

        // cache regex compiled patterns there
        std::unordered_map<std::string, std::regex> compiled_rex;

        for (auto j = m_data.begin(); j != m_data.end(); j++)
        {
            // execute rpn expression
            std::stack<std::string> rpn;

            for (auto i = result.begin(); i != result.end(); i++)
            {
                char a = (*i)[0];

                switch (a)
                {
                    case '\'':
                        rpn.push((*i).substr(1, (*i).length() - 2));
                        break;
                    case '/':
                        rpn.push(*i);
                        break;
                    case '$':
                    {
                        int index = atoi(&(*i)[1]) - 1;
                        std::string rv;

                        if (index >= 0 && static_cast<size_t>(index) < (*j).size())
                        {
                            rv = (*j).at(static_cast<size_t>(index));
                        }
                        rpn.push(rv);
                    }
                    break;
                    case '=':
                    case '!':
                        if (rpn.size() < 2)
                        {
                            throw std::runtime_error("Syntax error near ==.");
                        }
                        else
                        {
                            std::string t1 = rpn.top();
                            rpn.pop();
                            std::string t2 = rpn.top();
                            rpn.pop();

                            if ((*i).length() >= 3 && (*i)[2] == '~')
                            {
                                std::transform(t1.begin(), t1.end(), t1.begin(), ::toupper);
                                std::transform(t2.begin(), t2.end(), t2.begin(), ::toupper);
                            }

                            bool b = (t1 == t2);
                            if (a == '!')
                                b = !b;
                            rpn.push(b ? "T" : "F");
                        }
                        break;
                    case 'L':
                    case 'N':
                        if (rpn.size() < 2)
                        {
                            throw std::runtime_error("Syntax error near !=.");
                        }
                        else
                        {
                            std::string t1 = rpn.top();
                            rpn.pop();
                            std::string t2 = rpn.top();
                            rpn.pop();

                            std::unordered_map<std::string, std::regex>::const_iterator rei = compiled_rex.find(t1);
                            if (rei == compiled_rex.cend())
                            {
                                std::string regex_name = t1;
                                std::regex_constants::syntax_option_type regex_options
                                    = std::regex::ECMAScript | std::regex::optimize;
                                if (t1[0] == '/')
                                {
                                    size_t l = t1.length();
                                    while (t1[l - 1] != '/')
                                    {
                                        switch (t1[l - 1])
                                        {
                                            case 'i':
                                                regex_options |= std::regex::icase;
                                                break;
                                            default:
                                                break;
                                        }
                                        l--;
                                    }
                                    t1 = t1.substr(1, l - 2);
                                }
                                rei = compiled_rex.emplace(std::make_pair(regex_name, std::regex(t1, regex_options))).first;
                            }
                            std::smatch match;
                            bool b = std::regex_search(t2, match, (*rei).second);
                            if (a == 'N')
                                b = !b;
                            rpn.push(b ? "T" : "F");
                        }
                        break;
                    case 'A':
                        if (rpn.size() < 2)
                        {
                            throw std::runtime_error("Syntax error near AND.");
                        }
                        else
                        {
                            bool t1 = rpn.top() == "T";
                            rpn.pop();
                            bool t2 = rpn.top() == "T";
                            rpn.pop();
                            rpn.push((t1 && t2) ? "T" : "F");
                        }
                        break;
                    case 'O':
                        if (rpn.size() < 2)
                        {
                            throw std::runtime_error("Syntax error near OR.");
                        }
                        else
                        {
                            bool t1 = rpn.top() == "T";
                            rpn.pop();
                            bool t2 = rpn.top() == "T";
                            rpn.pop();
                            rpn.push((t1 || t2) ? "T" : "F");
                        }
                        break;
                }
            }

            matched = (rpn.size() == 1) && (rpn.top() == "T");

            if (matched)
            {
                r.push_back(*j);
                cache_data.rows.push_back(static_cast<size_t>(j - m_data.begin()));
            }
        }
        cache_data.access_ms = getUpTimeSeconds();

        while (m_cache.size() > UDT_CACHE_MAX_SIZE)
        {
            uint64_t access_ms_min = UINT64_MAX;
            auto kvm = m_cache.begin();
            for (auto kv = m_cache.begin(); kv != m_cache.end(); ++kv)
            {
                if (access_ms_min > kv->second.access_ms)
                {
                    access_ms_min = kv->second.access_ms;
                    kvm = kv;
                }
            }
            if (kvm != m_cache.end())
            {
                m_cache.erase(kvm);
            }
        }

        m_cache.emplace(query, std::move(cache_data));
    }
    else
    {
        r = m_data;
    }

    return r;
}

// UDT manager
UserDefinedTable& UserDefinedTables::table(const std::string& udt_name) const
{
    auto i = m_tables.find(udt_name);

    if (i == m_tables.end())
    {
        if (!m_storage || !m_registry)
            throw std::invalid_argument("no storage or registry");

        // make urn for udt document
        std::string urn = m_registry->makeDocumentURN(somi::document::URN::DataTable, udt_name);
        std::shared_ptr<const somi::document::Document> document;

        // load the source document from registry
        OFCondition cond = m_registry->getDocument(*m_storage, urn, document);

        if (cond.bad() || !document)
            throw std::runtime_error((std::string("failed to load document ") + urn + ", " + cond.text()).c_str());

        m_tables.emplace(udt_name, *document);

        i = m_tables.find(udt_name);
    }
    else
    {
        auto t_now = getUpTimeSeconds();

        if ((t_now - i->second.m_last_time_validated) > m_validation_interval)
        {
            somi::document::Meta meta;

            OFCondition cond = m_storage->getDocumentMeta(i->second.m_urn, meta);

            if (cond.good())
            {
                if (meta.updated() != i->second.m_document_timestamp)
                {
                    // timestamp does not match time to reload cached entry using new source document

                    std::shared_ptr<const somi::document::Document> document;

                    // load the source document from registry
                    cond = m_registry->getDocument(*m_storage, i->second.m_urn, document);

                    if (cond.good() && document)
                    {
                        // okay, just replace cached entry using fresh document
                        i->second = UserDefinedTable(*document);
                    }
                    else
                    {
                        // somiVLOG_WARN("Failed to refresh cached document %s", i->second.m_urn.c_str());
                    }
                }
            }
            else
            {
                // somiVLOG_WARN("Failed to re-validate cached document %s", i->second.m_urn.c_str());
            }

            i->second.m_last_time_validated = t_now;
        }
    }

    return i->second;
}

std::vector<std::vector<std::string>> UserDefinedTables::query(const std::string& udt_name, const std::string& query) const
{
    std::unique_lock locker(m_mutex);

    try
    {
        return table(udt_name).query(query);
    }
    catch (const std::exception&)
    {
        return {};
    }
}

std::string UserDefinedTables::digest(const std::string& udt_name) const
{
    std::unique_lock locker(m_mutex);

    try
    {
        return table(udt_name).digest();
    }
    catch (const std::exception&)
    {
        return {};
    }
}

bool UserDefinedTables::exists(const std::string& udt_name) const
{
    // make urn for udt document
    std::string urn = m_registry->makeDocumentURN(somi::document::URN::DataTable, udt_name);
    std::shared_ptr<const somi::document::Document> document;

    return m_registry->getDocument(*m_storage, urn, document).good() && document;
}

void UserDefinedTables::remove(const std::string& udt_name)
{
    std::unique_lock locker(m_mutex);
    std::string urn = m_registry->makeDocumentURN(somi::document::URN::DataTable, udt_name);
    m_registry->removeDocument(*m_storage, urn);

    // remove table from cache
    m_tables.erase(udt_name);
}

OFCondition UserDefinedTables::append(
    const std::string& udt_name, const std::vector<std::pair<std::string, std::string>>& data, char delimiter /*= ';'*/)
{
    std::unique_lock locker(m_mutex);

    // make urn for udt document
    std::string urn = m_registry->makeDocumentURN(somi::document::URN::DataTable, udt_name);
    std::string url = m_storage->makeDocumentFileURL(base_path_, udt_name, "csv");
    // make meta for udt document
    somi::document::Meta meta{ urn, 0, 0, url, "text/csv" };

    std::shared_ptr<const somi::document::Document> document;

    // load the source document from registry
    OFCondition cond = m_registry->getDocument(*m_storage, urn, document);
    if (cond.bad() || !document)
    {
        // create new table
        bool hasHeader = false;
        std::string header;
        std::string line;
        for (const auto& s : data)
        {
            if (!line.empty())
            {
                header += delimiter;
                line += delimiter;
            }
            header += s.first;
            line += s.second;
            hasHeader |= !s.first.empty();
        }
        header += '\n';
        line += '\n';

        // make document from text data
        document = std::make_shared<somi::document::Document>(
            meta, std::make_shared<const somi::document::Data>((hasHeader ? header + line : line)));

        return m_registry->putDocument(*m_storage, meta, document);
    }

    // we should append into exists table
    UserDefinedTable udt(*document);

    if (udt.columns().empty())
    {
        // exists table is empty, so just add data
        // create new table
        bool hasHeader = false;
        std::string header;
        std::string line;
        for (const auto& s : data)
        {
            if (!line.empty())
            {
                header += delimiter;
                line += delimiter;
            }
            header += s.first;
            line += s.second;
            hasHeader |= !s.first.empty();
        }
        header += '\n';
        line += '\n';

        // make document from text data
        document = std::make_shared<somi::document::Document>(
            meta, std::make_shared<const somi::document::Data>((hasHeader ? header + line : line)));
    }
    else
    {
        // update exists table
        std::vector<std::string> l;
        l.resize(std::max(udt.columns().size(), data.size()));
        size_t num0 = 0;
        size_t maxnum = 0;
        for (const auto& s : data)
        {
            if (!s.first.empty())
            {
                size_t num = 0;
                for (const auto& c : udt.columns())
                {
                    if (c == s.first)
                    {
                        l[num] = s.second;
                        maxnum = std::max(num + 1, maxnum);
                        break;
                    }
                    ++num;
                }
            }
            else
            {
                l[num0] = s.second;
                maxnum = std::max(num0 + 1, maxnum);
            }
            ++num0;
        }

        std::string line;
        for (size_t i = 0; i < maxnum; ++i)
        {
            if (!line.empty())
            {
                line += delimiter;
            }
            line += l[i];
        }
        line += '\n';

        std::string olddata{ document->data()->data().begin(), document->data()->data().end() };

        if (olddata.back() != '\n')
            olddata += '\n';

        // make document from text data
        document
            = std::make_shared<somi::document::Document>(meta, std::make_shared<const somi::document::Data>(olddata + line));
    }

    // remove table from cache
    m_tables.erase(udt_name);

    return m_registry->updateDocument(*m_storage, meta, document);
}


/// global definitions
static std::unique_ptr<UserDefinedTables> g_UDT;

void InitUDT(const std::string& base_path,
    std::shared_ptr<somi::document::Storage> storage,
    std::shared_ptr<somi::document::Registry> registry,
    unsigned int validation_interval)
{
    g_UDT = std::make_unique<UserDefinedTables>(base_path, storage, registry, validation_interval);
}

void FreeUDT()
{
    g_UDT.reset();
}

UserDefinedTables* getUDT()
{
    return g_UDT.get();
}

}
}