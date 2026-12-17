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

#include <somi/machine.h>
#include <unistd.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>

#ifdef _MSC_VER
#include <winsock2.h>
#include <iphlpapi.h>
#else
#include <sys/ioctl.h>
#include <sys/socket.h>
#ifdef __linux__
#include <linux/if.h>
#else
#include <net/if.h>
#include <net/if_dl.h>
#include <ifaddrs.h>
#endif
#endif

#include <cstring>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <exception>

namespace somi
{

Machine::Machine(const std::string& var_db_path) : m_var_db_path(var_db_path)
{
}

bool Machine::getLocalSerialNumber(std::string& serialNum) const
{
    uint64_t serial = 0;
    std::filesystem::path fileName;

    try
    {
        fileName = m_var_db_path;
        fileName /= "serial";
    }
    catch (const std::exception& e)
    {
        return false;
    }
    serial = 1;

    FILE* sin = fopen(fileName.c_str(), "r");
    if (sin)
    {
#ifdef _MSC_VER
        if (fscanf(sin, "%I64u", &serial) != 1)
            serial = 1;
#else
        unsigned long long ll_serial;
        if (fscanf(sin, "%llu", &ll_serial) == 1)
            serial = ll_serial;
#endif
        fclose(sin);
    }
    else
        return false;

    std::string value = std::to_string(serial);

    while (value.length() < 8)
        value = "0" + value;

    serialNum = value;

    return true;
}

bool Machine::getLocalHardwareId(std::string& hid, const std::string& hwaddr) const
{
    unsigned char mac[sizeof(uint64_t)];
    size_t mac_len = sizeof(uint64_t);
    std::vector<uint64_t> macs;

    /* implementation for Linux */
#ifdef _MSC_VER
    IP_ADAPTER_INFO AdapterInfo[16];  // Allocate information
    // for up to 16 NICs
    DWORD dwBufLen = sizeof(AdapterInfo);  // Save memory size of buffer
    memset(AdapterInfo, 0, dwBufLen);

    DWORD dwStatus = GetAdaptersInfo(  // Call GetAdapterInfo
        AdapterInfo,                   // [out] buffer to receive data
        &dwBufLen);                    // [in] size of receive data buffer

    if (dwStatus == ERROR_SUCCESS)  // Verify return value is
    {
        // valid, no buffer overflow

        PIP_ADAPTER_INFO pAdapterInfo = AdapterInfo;  // Contains pointer to
        // current adapter info
        do
        {
            switch (pAdapterInfo->Type)
            {
                case MIB_IF_TYPE_ETHERNET:
                case MIB_IF_TYPE_TOKENRING:
                {
                    memset(mac, 0x13, mac_len);
                    size_t info_len = pAdapterInfo->AddressLength > mac_len ? mac_len : pAdapterInfo->AddressLength;
                    memcpy(mac, pAdapterInfo->Address, info_len);
                    macs.push_back(*(reinterpret_cast<uint64_t*>(mac)));
                }
                break;
            }
            pAdapterInfo = pAdapterInfo->Next;  // Progress through
            // linked list
        } while (pAdapterInfo);  // Terminate if last adapter
    }
#else
#ifdef __linux__
    struct ifreq ifr;
    struct ifreq* IFR;
    struct ifconf ifc;
    int s;

    s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s != -1)
    {
        char buf[4096];

        ifc.ifc_len = sizeof(buf);
        ifc.ifc_buf = buf;
        ioctl(s, SIOCGIFCONF, &ifc);

        IFR = ifc.ifc_req;
        for (int i = ifc.ifc_len / static_cast<int>(sizeof(struct ifreq)); --i >= 0; IFR++)
        {
            strncpy(ifr.ifr_name, IFR->ifr_name, sizeof(ifr.ifr_name) - 1);
            ifr.ifr_name[sizeof(ifr.ifr_name) - 1] = '\0';
            if (ioctl(s, SIOCGIFFLAGS, &ifr) == 0)
            {
                if (!(ifr.ifr_flags & IFF_LOOPBACK))
                {
                    if (ioctl(s, SIOCGIFHWADDR, &ifr) == 0)
                    {
                        memset(mac, 0x13, mac_len);
                        memcpy(mac, ifr.ifr_hwaddr.sa_data, 6);
                        macs.push_back(*(reinterpret_cast<uint64_t*>(mac)));
                    }
                }
            }
        }
        ::close(s);
    }
#else
    // FreeBSD, Darwin
    struct ifaddrs* ifa = NULL;

    getifaddrs(&ifa);

    while (ifa != NULL)
    {
        struct sockaddr_dl* dl = reinterpret_cast<struct sockaddr_dl*>(ifa)->ifa_addr;
        if (dl->sdl_nlen > 0 /*&& strncmp(buf, dl->sdl_data, dl->sdl_nlen) == 0*/)
        {
            memset(mac, 0x13, mac_len);
            memcpy(mac, LLADDR(dl), 6);
            macs.push_back(*(reinterpret_cast<uint64_t*>(mac)));
        }
        else
        {
            ifa = ifa->ifa_next;
        }
    }
#endif
#endif

    if (!macs.size())
    {
        return false;
    }

    uint64_t hw64sign = macs[0];

    if (hwaddr.length())
    {
        unsigned char pmac[sizeof(uint64_t)];
        size_t pmac_len = sizeof(uint64_t);
        size_t d = 0;

        memset(pmac, 0x13, pmac_len);
        for (unsigned int i = 0; i < hwaddr.length(); i++)
        {
            char c = static_cast<char>(std::toupper(static_cast<int>(hwaddr[i])));
            switch (c)
            {
                case '0':
                case '1':
                case '2':
                case '3':
                case '4':
                case '5':
                case '6':
                case '7':
                case '8':
                case '9':
                    if (d % 2)
                    {
                        pmac[d >> 1] = (pmac[d >> 1] & 0xF0) | static_cast<unsigned char>(c - '0');
                    }
                    else
                    {
                        pmac[d >> 1] = (pmac[d >> 1] & 0x0F) | static_cast<unsigned char>((c - '0') << 4);
                    }
                    d++;
                    break;
                case 'A':
                case 'B':
                case 'C':
                case 'D':
                case 'E':
                case 'F':
                    if (d % 2)
                    {
                        pmac[d >> 1] = (pmac[d >> 1] & 0xF0) | static_cast<unsigned char>(c - 'A' + 0xA);
                    }
                    else
                    {
                        pmac[d >> 1] = (pmac[d >> 1] & 0x0F) | static_cast<unsigned char>((c - 'A' + 0xA) << 4);
                    }
                    d++;
                    break;
            }
        }
        uint64_t pref_mac = *(reinterpret_cast<uint64_t*>(pmac));
        const auto find_it = std::find_if(macs.cbegin(),
            macs.cend(),
            [pref_mac](const auto& m)
            {
                return m == pref_mac;
            });

        if (find_it != macs.cend())
        {
            hw64sign = *find_it;
        }
    }

    hw64sign ^= 0x33F68945FC3BF35ELL;

    hid = std::to_string(hw64sign);

    return true;
}

}