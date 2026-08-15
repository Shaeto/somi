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

#ifndef NSSOMI_CIDR_H
#define NSSOMI_CIDR_H

#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>

namespace somi
{

namespace net
{

/// universal parser and representation for IPv4/6 and subnets
class CIDR
{
public:
    CIDR()
    {
        clear();
    }
    CIDR(const std::string& addr)
    {
        parse(addr);
    }

    bool parse(const std::string& addr)
    {
        return (addr.find_first_of(':') == std::string::npos) ? parse4(addr) : parse6(addr);
    }

    void clear()
    {
        m_size = 32;
        m_mask = 32;
        m_low[0] = m_low[1] = 0;
        m_high[0] = m_high[1] = static_cast<uint64_t>(0xffffffffffffffff);
        m_inversion = false;
    }

    bool contains(const CIDR& addr) const
    {
        if (m_size != addr.m_size)
            return false;

        if (m_size == 32)
        {
            // IPv4
            bool b = m_low[1] <= addr.m_low[1] && m_high[1] >= addr.m_high[1];

            return m_inversion ? !b : b;
        }

        // IPv6
        if (m_low[0] > addr.m_low[0] || m_low[1] > addr.m_low[1])
            return m_inversion;

        if (m_high[0] < addr.m_high[0] || m_high[1] < addr.m_high[1])
            return m_inversion;

        return !m_inversion;
    }

    bool contains(const std::string& addr) const
    {
        CIDR c;

        if (!c.parse(addr))
            return false;

        return contains(c);
    }

    // method provided only for compatibility with router < 5.x
    // do not use it in 5+!
    static bool match(const std::string& addr, const std::string& pattern)
    {
        if (!pattern.length() || pattern == "*")
            return true;

        if (pattern.find_first_of('/') != std::string::npos)
        {
            // ipv4/ipv6 mask ?

            CIDR pattern_cidr;

            if (!pattern_cidr.parse(pattern))
                return false;

            return pattern_cidr.contains(addr);
        }

        if (pattern[0] == '!')
        {
            if (addr.length() != (addr.length() - 1))
                return true;

            return strcmp(addr.c_str(), pattern.c_str() + 1) != 0;
        }

        return addr == pattern;
    }

    bool isSingle() const
    {
        return m_size == 32 ? m_mask == 32 : m_mask == 128;
    }

    bool isIPv4() const
    {
        return m_size == 32;
    }

    bool isIPv6() const
    {
        return m_size == 128;
    }

protected:
    bool parse4(const std::string& addr)
    {
        clear();

        m_mask = 32;
        m_size = 32;
        size_t mask_pos = addr.find_first_of('/');

        std::string laddr;

        if (mask_pos != std::string::npos)
        {
            errno = 0;
            m_mask = static_cast<int>(strtol(addr.substr(mask_pos + 1).c_str(), NULL, 10));
            if (errno)
                return false;

            if (m_mask < 0 || m_mask > 32)
                return false;

            if (addr[0] == '!')
            {
                m_inversion = true;
                laddr = addr.substr(1, mask_pos - 1);
            }
            else
                laddr = addr.substr(0, mask_pos);
        }
        else
            laddr = addr;

        uint32_t a = 0;

        int i = 0;
        while (i < 4)
        {
            int d = -1;
            size_t pos = laddr.find_first_of('.');

            if (pos == std::string::npos)
            {
                errno = 0;
                d = static_cast<int>(strtol(laddr.c_str(), NULL, 10));
                if (errno)
                    return false;
                laddr.erase();
            }
            else
            {
                errno = 0;
                d = static_cast<int>(strtol(laddr.substr(0, pos).c_str(), NULL, 10));
                if (errno)
                    return false;
                laddr.erase(0, pos + 1);
            }
            if (d < 0 || d > 255)
                return false;
            if (!laddr.length() && i < 3)
                return false;
            a |= ((static_cast<uint32_t>(d)) & 0xff) << (3 - i) * 8;
            i++;
        }
        if (laddr.length())
            return false;

        m_low[1] = a;
        m_high[1] = a;

        if (m_mask < 32)
        {
            uint32_t m = 0;
            for (i = 1; i <= m_mask; i++)
                m |= (static_cast<uint32_t>(1)) << (m_size - i);
            m_low[1] = m_low[1] & static_cast<uint64_t>(m);
            m_high[1] = m_low[1] ^ (static_cast<uint64_t>(m) ^ 0xffffffff);
        }
        return true;
    }

    bool parse6(const std::string& addr)
    {
        clear();

        m_mask = 128;
        m_size = 128;
        size_t mask_pos = addr.find_first_of('/');

        std::string laddr;

        if (mask_pos != std::string::npos)
        {
            errno = 0;
            m_mask = static_cast<int>(strtol(addr.substr(mask_pos + 1).c_str(), NULL, 10));
            if (errno)
                return false;

            if (m_mask < 0 || m_mask > 128)
                return false;

            if (addr[0] == '!')
            {
                m_inversion = true;
                laddr = addr.substr(1, mask_pos - 1);
            }
            else
                laddr = addr.substr(0, mask_pos);
        }
        else
            laddr = addr;

        std::vector<uint32_t> row;

        bool beda = false;

        if (laddr.substr(0, 2) == "::")
        {
            laddr.erase(0, 2);
            row.push_back(0xbedabeda);
            beda = true;
        }
        int i = 0;
        while (i < 8 && laddr.length())
        {
            uint32_t d = 0;
            size_t pos = laddr.find_first_of(':');

            if (pos == std::string::npos)
            {
                errno = 0;
                d = static_cast<uint32_t>(strtol(laddr.c_str(), NULL, 16));
                if (errno)
                    return false;
                laddr.erase();
            }
            else
            {
                errno = 0;
                std::string next = laddr.substr(0, pos);
                if (next.length() == 0)
                {
                    if (beda)
                        return false;
                    d = 0xbedabeda;
                    beda = true;
                }
                else
                {
                    d = static_cast<uint32_t>(strtol(next.c_str(), NULL, 16));
                    if (errno)
                        return false;
                }
                laddr.erase(0, pos + 1);
            }
            if (d != 0xbedabeda && (/*d < 0x0000 ||*/ d > 0xffff))
                return false;
            row.push_back(d);
            i++;
        }
        if (laddr.length())
            return false;

        for (auto it = row.cbegin(); it != row.cend(); it++)
        {
            if (*it == 0xbedabeda)
            {
                while (row.size() < 9)
                    it = row.insert(it, 0);

                it = std::find_if(row.cbegin(),
                    row.cend(),
                    [](auto a)
                    {
                        return a == 0xbedabeda;
                    });
                if (it != row.cend())
                {
                    row.erase(it);
                }
                break;
            }
        }
        if (row.size() != 8)
            return false;

        m_low[0] = m_high[0] = static_cast<uint64_t>(row[0]) << 48 | static_cast<uint64_t>(row[1]) << 32
            | static_cast<uint64_t>(row[2]) << 16 | static_cast<uint64_t>(row[3]);
        m_low[1] = m_high[1] = static_cast<uint64_t>(row[4]) << 48 | static_cast<uint64_t>(row[5]) << 32
            | static_cast<uint64_t>(row[6]) << 16 | static_cast<uint64_t>(row[7]);

        if (m_mask < 128)
        {
            uint64_t m = 0;

            int mask1 = m_mask > 64 ? 64 : m_mask;
            for (i = 1; i <= mask1; i++)
                m |= (static_cast<uint64_t>(1)) << (64 - i);
            m_low[0] = m_low[0] & static_cast<uint64_t>(m);
            m_high[0] = m_low[0] ^ (static_cast<uint64_t>(m) ^ 0xffffffffffffffffULL);

            m = 0;
            for (i = 1; i <= (m_mask - 64); i++)
                m |= (static_cast<uint64_t>(1)) << (64 - i);
            m_low[1] = m_low[1] & static_cast<uint64_t>(m);
            m_high[1] = m_low[1] ^ (static_cast<uint64_t>(m) ^ 0xffffffffffffffffULL);
        }

        return true;
    }

private:
    uint64_t m_low[2];
    uint64_t m_high[2];
    int m_mask;
    int m_size;
    bool m_inversion;
};
}
}
#endif