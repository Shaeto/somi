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

#ifndef NSSOMI_CIDR_H
#define NSSOMI_CIDR_H

#include <stdint.h>
#include <string.h>
#include <string>
#include <string_view>
#include <charconv>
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
    CIDR(std::string_view addr)
    {
        parse(addr);
    }

    bool parse(std::string_view addr)
    {
        return (addr.find_first_of(':') == std::string_view::npos) ? parse4(addr) : parse6(addr);
    }

    void clear()
    {
        m_size = 32;
        m_mask = 32;
        m_low[0] = m_low[1] = 0;
        m_high[0] = m_high[1] = 0xffffffffffffffffull;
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

    bool contains(std::string_view addr) const
    {
        CIDR c;

        if (!c.parse(addr))
            return false;

        return contains(c);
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
    bool parse4(std::string_view addr)
    {
        clear();

        m_mask = 32;
        m_size = 32;
        size_t mask_pos = addr.find_first_of('/');

        std::string_view laddr;

        if (mask_pos != std::string_view::npos)
        {
            std::string_view sv = addr.substr(mask_pos + 1);
            auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), m_mask, 10);
            if (ec != std::errc())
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

            if (pos == std::string_view::npos)
            {
                auto [ptr, ec] = std::from_chars(laddr.data(), laddr.data() + laddr.size(), d, 10);
                if (ec != std::errc())
                    return false;
                laddr = "";
            }
            else
            {
                std::string_view sv = laddr.substr(0, pos);
                auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), d, 10);
                if (ec != std::errc())
                    return false;
                laddr = laddr.substr(pos + 1);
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

    bool parse6(std::string_view addr)
    {
        clear();

        m_mask = 128;
        m_size = 128;
        size_t mask_pos = addr.find_first_of('/');

        std::string_view laddr;

        if (mask_pos != std::string_view::npos)
        {
            std::string_view sv = addr.substr(mask_pos + 1);
            auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), m_mask, 10);
            if (ec != std::errc())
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
            laddr = laddr.substr(2);
            row.push_back(0xbedabeda);
            beda = true;
        }
        int i = 0;
        while (i < 8 && laddr.length())
        {
            uint32_t d = 0;
            size_t pos = laddr.find_first_of(':');

            if (pos == std::string_view::npos)
            {
                auto [ptr, ec] = std::from_chars(laddr.data(), laddr.data() + laddr.size(), d, 10);
                if (ec != std::errc())
                    return false;
                laddr = "";
            }
            else
            {
                errno = 0;
                std::string_view next = laddr.substr(0, pos);
                if (next.length() == 0)
                {
                    if (beda)
                        return false;
                    d = 0xbedabeda;
                    beda = true;
                }
                else
                {
                    auto [ptr, ec] = std::from_chars(next.data(), next.data() + next.size(), d, 16);
                    if (ec != std::errc())
                        return false;
                }
                laddr = laddr.substr(pos + 1);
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
                m |= 1ull << (64 - i);
            m_low[0] = m_low[0] & m;
            m_high[0] = m_low[0] ^ (m ^ 0xffffffffffffffffULL);

            m = 0;
            for (i = 1; i <= (m_mask - 64); i++)
                m |= 1ull << (64 - i);
            m_low[1] = m_low[1] & m;
            m_high[1] = m_low[1] ^ (m ^ 0xffffffffffffffffULL);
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