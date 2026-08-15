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

#include <dcmtk/dcmdata/dcspchrs.h>
#include <somi/intl.h>
#include <somi/intldsi.h>
#include <somi/dsi.h>
#include <somi/utils/strutil.h>
#include <dcmtk/ofstd/ofcond.h>
#include <string.h>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace somi
{

namespace intl
{

static SpecificCharacterSetCache g_intl_csp_cache;

namespace dsi
{

node::node()
{
}

node::node(const somi::dsi::node& that) : somi::dsi::node(that)
{
}

node::node(somi::dsi::node&& that) : somi::dsi::node(that)
{
}

node::node(node&& that) : somi::dsi::node(that), m_enc(std::move(that.m_enc))
{
}

const node& node::initCS(bool force_conversion, unsigned int flags)
{
    std::string cs;

    somi::dsi::node::find(0x00080005, cs);

    if (m_enc.get() != nullptr)
    {
        g_intl_csp_cache.freeConverter(std::move(m_enc));
    }

    if (cs.empty())
        somi::dsi::node::find("def_charset", cs);

    if (cs.empty())
        cs = "ISO_IR 6";

    if (force_conversion || cs != "ISO_IR 192")
    {
        m_enc = g_intl_csp_cache.getConverter(cs, flags);
    }

    return *this;
}

bool node::find(std::string_view name, std::string& value, std::string_view def) const
{
    bool r = somi::dsi::node::find(name, value, def);

    if (r && value.length())
    {
        if (m_enc)
        {
            std::string b;
            if ((*m_enc)->convertString(value, b).good())
            {
                value = b;
                return true;
            }
        }
    }
    return r;
}

bool node::getString(const somi::dsi::tag_item* item, std::string& value, int pos, char delim) const
{
    bool r = false;

    if ((item->flags & DSI_FLAG_STRING) && m_enc)
    {
        // retrieve array of strings without parsing
        r = somi::dsi::node::getString(item, value);

        if (r && value.length())
        {
            std::string s;
            if ((*m_enc)->convertString(value, s).good())
            {
                char* posStart = s.data();
                size_t valLen = s.length();

                if (pos >= 0)
                {
                    /* iterate over all value components */
                    while (posStart != NULL)
                    {
                        /* search for next component separator */
                        char* posEnd = strchr(posStart, delim);
                        const size_t length = (posEnd == NULL) ? valLen - static_cast<size_t>(posStart - s.data())
                                                               : static_cast<size_t>(posEnd - posStart);
                        if (pos == 0)
                        {
                            if (length)
                            {
                                value.assign(posStart, length);
                            }
                            else
                            {
                                value.clear();
                            }
                            break;
                        }
                        posStart = (posEnd == NULL) ? NULL : posEnd + 1;
                        pos--;
                    }
                    if (pos < 0)
                        return false;
                }
                else
                {
                    if (valLen)
                    {
                        value.assign(posStart, valLen);
                    }
                    else
                    {
                        value.clear();
                    }
                }
            }
            else
                return false;
        }
    }
    else
    {
        return somi::dsi::node::getString(item, value, pos, delim);
    }

    return r;
}

bool node::getStrings(const somi::dsi::tag_item* item, std::vector<std::string>& values, char delim, bool trimSpaces) const
{
    bool r = false;

    if ((item->flags & DSI_FLAG_STRING) && m_enc)
    {
        values.clear();

        std::string s;

        // retrieve array of strings without parsing
        r = somi::dsi::node::getString(item, s);

        if (r && s.length())
        {
            std::string value;
            if ((*m_enc)->convertString(s, value).good())
            {
                size_t posStart = 0;
                size_t valLen = value.length();

                /* iterate over all value components */
                while (posStart != std::string::npos)
                {
                    /* search for next component separator */
                    const size_t posEnd = value.find(delim, posStart);
                    const size_t length = (posEnd == std::string::npos) ? valLen - posStart : posEnd - posStart;
                    std::string subs = value.substr(posStart, length);

                    if (trimSpaces)
                    {
                        values.push_back(somi::strutil::trim(subs));
                    }
                    else
                    {
                        values.push_back(subs);
                    }
                    posStart = (posEnd == std::string::npos) ? posEnd : posEnd + 1;
                }
            }
            else
                return false;
        }
    }
    else
    {
        return somi::dsi::node::getStrings(item, values, delim, trimSpaces);
    }

    return r;
}

node::~node()
{
    if (m_enc.get() != nullptr)
    {
        g_intl_csp_cache.freeConverter(std::move(m_enc));
    }
}

}
}
}
