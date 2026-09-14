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

#include <somi/config.h>
#include <dcmtk/ofstd/ofdatime.h>
#include <somi/utils/utils.h>
#include <ctype.h>
#include <dcmtk/config/osconfig.h>
#include <dcmtk/ofstd/ofdate.h>
#include <dcmtk/ofstd/oftime.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdlib.h>
#include <unistd.h>
#include <cstring>
#include <chrono>
#include <ctime>
#include <charconv>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

BEGIN_EXTERN_C
#ifdef HAVE_SYS_TIME_H
#include <sys/time.h>
#endif
END_EXTERN_C

#ifdef _MSC_VER
#include <process.h>
#include <io.h>
#include <time.h>
#endif

#ifndef _MSC_VER
#include <uuid/uuid.h>
#else
#include <rpc.h>
#endif

// #include <process.h>
#ifdef HAVE_INTTYPES_H
#include <inttypes.h>
#endif

using namespace std::literals::string_view_literals;

bool createGUID(std::string& uuid)
{
#ifdef _MSC_VER
    UUID u;
    TCHAR* s;
#ifdef _UNICODE
    RPC_WSTR str;
#else
    RPC_CSTR str;
#endif

    if (UuidCreate(&u) != RPC_S_OK)
        return false;

    if (UuidToString(&u, &str) != RPC_S_OK)
    {
        return false;
    }

    uuid.clear();
    s = reinterpret_cast<char*>(str);
    for (int i = 0; s[i]; i++)
    {
        uuid += s[i];
    }
    RpcStringFree(&str);
#else
    char str[256];
    uuid_t u;

    uuid_generate(u);
    uuid_unparse(u, str);

    uuid = str;
#endif
    if (uuid.empty())
        return false;
    return true;
}

std::string createGUID(void)
{
    std::string uid;

    if (!createGUID(uid))
    {
        // generate pseudo uid using timers and random ?
        return "";
    }

    return uid;
}

int64_t dayNumber(unsigned int year, unsigned int month, unsigned int day, bool gregorian)
{
    int year_ = static_cast<int>(year);

    if (month < 3)
    {
        year_ -= 1;
        month += 12;
    }  // move origin to march 1st

    return static_cast<int64_t>(year_) * 365 + year / 4 + (gregorian ? -year_ / 100 + year_ / 400 : 0) + (month + 1) * 153 / 5
        - 123 + day;
}

int64_t dayNumber(OFDate* date, bool gregorian)
{
    if (!date)
    {
        return 0;
    }

    return dayNumber(date->getYear(), date->getMonth(), date->getDay(), gregorian);
}

void dayDate(int n, OFDate* date, [[maybe_unused]] bool gregorian)  // convert day number into date
{
    unsigned int year, month, day;
    int m, y = 0;
    /*
        if(gregorian) {
            m = n/146097;  y += m*400;  n -= m*146097; // 400 years periods
            if(j==146096) { d->an=a+400; d->mois=2; d->jour=29; return; }
            m = n/36524;   y += m*100;  n -= m*36524;  // 100 years periods
        }
    */
    m = n / 1461;
    y += m * 4;
    n -= m * 1461;  // 4 years periods
    if (n == 1460)
    {
        year = static_cast<unsigned int>(y) + 4;
        month = 2;
        day = 29;
        goto done;
    }
    m = n / 365;
    y += m;
    n -= m * 365;  // 1 year periods
    m = (n + 31) * 5 / 153 + 2;
    n -= (m + 1) * 153 / 5 - 123;
    if (m > 12)
    {
        y += 1;  // restore origin to january 1st
        m -= 12;
    }
    year = static_cast<unsigned int>(y);
    month = static_cast<unsigned int>(m);
    day = static_cast<unsigned int>(n);
    goto done;

done:
    if (date)
    {
        date->setDate(year, month, day);
    }
}

// convert dicom DT to Unix Epoch (UTC based)
bool dtvr2epoch(time_t& r, const char* dt, int len)
{
    return dtvr2epoch(r, std::string(dt, len >= 0 ? static_cast<size_t>(len) : strlen(dt)));
}

bool dtvr2epoch(time_t& r, const std::string& dt)
{
    OFDateTime datetime;

    if (!datetime.setISOFormattedDateTime(dt))
        return false;

    const OFTime t = datetime.getTime();
    const OFDate d = datetime.getDate();

    if (d.getYear() >= 1970)
    {
        struct tm info;

        info.tm_wday = info.tm_yday = 0;
        info.tm_year = static_cast<int>(d.getYear()) - 1900;
        info.tm_mon = static_cast<int>(d.getMonth()) - 1;
        info.tm_mday = static_cast<int>(d.getDay());
        info.tm_hour = static_cast<int>(t.getHour());
        info.tm_min = static_cast<int>(t.getMinute());
        info.tm_sec = static_cast<int>(t.getSecond());
        info.tm_isdst = -1;  // (info.tm_mday == 1 && info.tm_mon == 0 && info.tm_year == 70) ? 0 : -1;

        int64_t tzshift;

        if (dt.find_first_of("+-") != std::string::npos)
        {
            info.tm_isdst = 0;

            r = mktime(&info);

            tzshift = static_cast<int64_t>(t.getTimeZone() * 3600.0);

#ifdef _MSC_VER
            tzshift += _timezone;
#else
            tzshift += timezone;
#endif

            if (tzshift < r)
            {
                r -= tzshift;
            }
            else
                r = 0;
        }
        else
        {
            r = mktime(&info);
        }
    }
    else
    {
        try
        {
            std::chrono::sys_days dp
                = std::chrono::sys_days{ std::chrono::year_month_day{ std::chrono::year(static_cast<int>(d.getYear()))
                    / std::chrono::month(d.getMonth()) / std::chrono::day(d.getDay()) } };
            std::chrono::system_clock::time_point stp = dp + std::chrono::hours(t.getHour())
                + std::chrono::minutes(t.getMinute()) + std::chrono::seconds(static_cast<long>(t.getSecond()));

            if (dt.find_first_of("+-") != std::string::npos)
            {
                stp -= std::chrono::seconds(static_cast<long int>(t.getTimeZone() * 3600.0));
            }

            auto elapsed_sec
                = std::chrono::duration_cast<std::chrono::seconds>(stp - std::chrono::system_clock::from_time_t(0));
            r = std::chrono::system_clock::to_time_t(std::chrono::system_clock::time_point(elapsed_sec));
        }
        catch (const std::out_of_range& /*e*/)
        {
            return false;
        }
    }

    return true;
}

bool dt_or_da_to_epoch(time_t& r, const std::string& dt)
{
    if (dt.length() == 6)
    {
        // HHMMSS
        return dtvr2epoch(r, "19700101" + dt);
    }
    if (dt.length() == 8)
    {
        // YYYYMMDD or HH:MM:SS
        if (dt[2] == ':')
            return dtvr2epoch(r, "1970-01-01 " + dt);
        else
            return dtvr2epoch(r, dt + "000000");
    }
    else if (dt.length() == 10)
    {
        // YYYY-MM-DD
        return dtvr2epoch(r, dt + " 00:00:00");
    }
    else if (dt == "today")
    {
        OFDate ldt;

        ldt.setCurrentDate();
        char buf[64];
        snprintf(buf, sizeof(buf) - 1, "%04u%02u%02u000000", ldt.getYear(), ldt.getMonth(), ldt.getDay());
        return dtvr2epoch(r, buf);
    }
    else if (dt == "now")
    {
        r = time(0);
        return true;
    }
    // full date/time ?
    return dtvr2epoch(r, dt);
}

// converts DICOM VR AS to seconds
// skips spaces
bool dicom_age_to_seconds(uint64_t& r, const std::string& as)
{
    size_t pos = 0, opcode = 0;
    constexpr uint64_t pw[] = { 1, 10, 100, 1000 };
    uint64_t m = 1;
    r = 0;

    for (size_t i = as.length(); i > 0; i--)
    {
        const char c = as[i - 1];

        if (c == ' ')
            continue;

        switch (opcode)
        {
            case 0:
                // period
                switch (c)
                {
                    case 'D':
                        m = 60 * 60 * 24;
                        break;
                    case 'W':
                        m = 60 * 60 * 24 * 7;
                        break;
                    case 'M':
                        m = 60 * 60 * 24 * 30;
                        break;
                    case 'Y':
                        m = 60 * 60 * 24 * 365;
                        break;
                    default:
                        return false;
                }
                opcode++;
                break;
            case 1:
                // digits
                if (!isdigit(c))
                    return false;
                r += static_cast<uint64_t>(c - '0') * pw[pos++];
                break;
            default:
                return false;
        }
    }
    r *= m;
    return opcode == 1 ? true : false;
}

static bool parse_p8601(unsigned int& years,
    unsigned int& months,
    unsigned int& days,
    unsigned int& hours,
    unsigned int& minutes,
    unsigned int& seconds,
    const std::string& p)
{
    static const char* p_state = "YMD";
    static const char* t_state = "HMS";

    const char *p_s = p_state, *t_s = t_state;
    size_t pos = 0, len = p.length();

    if (p.at(pos++) != 'P')
        return false;

    years = months = days = hours = minutes = seconds = 0;

    while (*p_s)
    {
        if (pos >= len)
            return true;

        unsigned int n = 0;
        while (pos < len && p.at(pos) >= '0' && p.at(pos) <= '9')
        {
            n = n * 10 + static_cast<unsigned int>(p.at(pos++) - '0');
        }
        if (pos >= len)
            return false;

        char m = p.at(pos);
        if (m == 'T')
        {
            break;
        }
        pos++;

        while (*p_s && *p_s != m)
            p_s++;

        if (!*p_s)
            return false;
        p_s++;

        switch (m)
        {
            case 'Y':
                years = n;
                break;
            case 'M':
                months = n;
                break;
            case 'D':
                days = n;
                break;
            default:
                return false;
        }
    }

    if (pos >= len)
        return true;

    if (p.at(pos++) != 'T')
        return false;

    while (*t_s)
    {
        if (pos >= len)
            return true;

        unsigned int n = 0;
        while (pos < len && p.at(pos) >= '0' && p.at(pos) <= '9')
        {
            n = n * 10 + static_cast<unsigned int>(p.at(pos++) - '0');
        }
        if (pos >= len)
            return false;

        char m = p.at(pos++);

        while (*t_s && *t_s != m)
            t_s++;

        if (!*t_s)
            return false;
        t_s++;

        switch (m)
        {
            case 'H':
                hours = n;
                break;
            case 'M':
                minutes = n;
                break;
            case 'S':
                seconds = n;
                break;
            default:
                return false;
        }
    }

    return pos >= len ? true : false;
}

// today/P3Y6M4DT12H30M17S = 3 years 6 months 4 days 12h 30m 17s in future from now
// P3Y6M4DT12H30M17S/today = 3 years 6 months 4 days 12h 30m 17s in past before now
// 2011-12-15/P3Y = 3 years after 2011-12-15
// P3Y/2011-12-15 = 3 years before 2011-12-15
// 2011-12-15
// etc etc
bool date8601_to_epoch(time_t& r, const std::string& dt)
{
    size_t dp = dt.find('/');
    if (dp == std::string::npos)
    {
        return dt_or_da_to_epoch(r, dt);
    }

    std::string ldt = dt.substr(0, dp), rdt = dt.substr(dp + 1);

    unsigned int years, months, days, hours, minutes, seconds;

    if (ldt.at(0) == 'P')
    {
        time_t rt = 0;
        if (!parse_p8601(years, months, days, hours, minutes, seconds, ldt))
            return false;
        if (!dt_or_da_to_epoch(rt, rdt))
            return false;

        try
        {
            std::chrono::time_point bpt = std::chrono::system_clock::from_time_t(rt);
            if (years)
                bpt -= std::chrono::years(years);
            if (months)
                bpt -= std::chrono::months(months);
            if (days)
                bpt -= std::chrono::days(days);
            if (hours)
                bpt -= std::chrono::hours(hours);
            if (minutes)
                bpt -= std::chrono::minutes(minutes);
            if (seconds)
                bpt -= std::chrono::seconds(seconds);

            auto elapsed_sec
                = std::chrono::duration_cast<std::chrono::seconds>(bpt - std::chrono::system_clock::from_time_t(0));
            r = std::chrono::system_clock::to_time_t(std::chrono::system_clock::time_point(elapsed_sec));
        }
        catch (const std::out_of_range& /*e*/)
        {
            return false;
        }

        return true;
    }

    time_t rt = 0;
    if (!parse_p8601(years, months, days, hours, minutes, seconds, rdt))
        return false;
    if (!dt_or_da_to_epoch(rt, ldt))
        return false;

    try
    {
        std::chrono::time_point bpt = std::chrono::system_clock::from_time_t(rt);
        if (years)
            bpt += std::chrono::years(years);
        if (months)
            bpt += std::chrono::months(months);
        if (days)
            bpt += std::chrono::days(days);
        if (hours)
            bpt += std::chrono::hours(hours);
        if (minutes)
            bpt += std::chrono::minutes(minutes);
        if (seconds)
            bpt += std::chrono::seconds(seconds);

        auto elapsed_sec = std::chrono::duration_cast<std::chrono::seconds>(bpt - std::chrono::system_clock::from_time_t(0));
        r = std::chrono::system_clock::to_time_t(std::chrono::system_clock::time_point(elapsed_sec));
    }
    catch (const std::out_of_range& /*e*/)
    {
        return false;
    }

    return true;
}

std::string epoch2localtime_str(const time_t dt, bool showTimeZone)
{
    std::string timeStr;
    OFDateTime datetime;

    struct tm t;

#ifdef _MSC_VER
    localtime_s(&t, &dt);
#else
    localtime_r(&dt, &t);
#endif

    datetime.setDateTime(static_cast<unsigned int>(t.tm_year) + 1900,
        static_cast<unsigned int>(t.tm_mon) + 1,
        static_cast<unsigned int>(t.tm_mday),
        static_cast<unsigned int>(t.tm_hour),
        static_cast<unsigned int>(t.tm_min),
        static_cast<unsigned int>(t.tm_sec),
        OFTime::getLocalTimeZone());

    datetime.getISOFormattedDateTime(timeStr, true, false, showTimeZone, true, " ");

    return timeStr;
}

std::string epoch2utctime_str(const time_t dt, bool showTimeZone)
{
    std::string timeStr;
    OFDateTime datetime;

    struct tm t;

#ifdef _MSC_VER
    gmtime_s(&t, &dt);
#else
    gmtime_r(&dt, &t);
#endif

    datetime.setDateTime(static_cast<unsigned int>(t.tm_year) + 1900,
        static_cast<unsigned int>(t.tm_mon) + 1,
        static_cast<unsigned int>(t.tm_mday),
        static_cast<unsigned int>(t.tm_hour),
        static_cast<unsigned int>(t.tm_min),
        static_cast<unsigned int>(t.tm_sec));

    datetime.getISOFormattedDateTime(timeStr, true, false, showTimeZone, true, " ");

    return timeStr;
}

std::string epochms2local8601_str(time_t dt)
{
    std::string str, fmt;

    time_t now = dt / 1000;
    time_t short_now = dt % 1000;

    str.resize(128);
    fmt.resize(128);

    struct tm t;
#ifdef _MSC_VER
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif

    {
        size_t printed = std::strftime(fmt.data(), fmt.length() - 1, "%FT%T.%%d%z", &t);
        if (printed == 0)
            return "";
        fmt.resize(printed);
    }

    {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
        int printed = std::snprintf(str.data(), str.length() - 1, fmt.c_str(), static_cast<int>(short_now));
#pragma GCC diagnostic pop
        if (printed <= 0)
            return "";
        str.resize(static_cast<size_t>(printed));
    }

    return str;
}

std::string epoch2local8601_str(time_t dt)
{
    std::string str;

    time_t now = dt;

    str.resize(128);

    struct tm t;
#ifdef _MSC_VER
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif

    {
        size_t printed = std::strftime(str.data(), str.length() - 1, "%FT%T%z", &t);
        if (printed == 0)
            return "";
        str.resize(printed);
    }

    return str;
}

std::string epochms2utc8601_str(time_t dt)
{
    std::string str;

    time_t now = dt / 1000;
    time_t short_now = dt % 1000;

    str.resize(128);

    struct tm t;
#ifdef _MSC_VER
    gmtime_s(&t, &now);
#else
    gmtime_r(&now, &t);
#endif
    int printed = snprintf(str.data(),
        str.length() - 1,
        "%04d-%02d-%02dT%02d:%02d:%02d.%dZ",
        t.tm_year + 1900,
        t.tm_mon + 1,
        t.tm_mday,
        t.tm_hour,
        t.tm_min,
        t.tm_sec,
        static_cast<int>(short_now));

    if (printed < 0)
    {
        str = "";
    }
    else
        str.resize(static_cast<size_t>(printed));

    return str;
}

std::string epoch2utc8601_str(time_t dt)
{
    std::string str;

    time_t now = dt;

    str.resize(128);

    struct tm t;
#ifdef _MSC_VER
    gmtime_s(&t, &now);
#else
    gmtime_r(&now, &t);
#endif
    int printed = snprintf(str.data(),
        str.length() - 1,
        "%04d-%02d-%02dT%02d:%02d:%02dZ",
        t.tm_year + 1900,
        t.tm_mon + 1,
        t.tm_mday,
        t.tm_hour,
        t.tm_min,
        t.tm_sec);

    if (printed < 0)
    {
        str = "";
    }
    else
        str.resize(static_cast<size_t>(printed));

    return str;
}

uint64_t getTimeMilliseconds(void)
{
#ifdef _MSC_VER
#define DELTA_EPOCH_IN_MICROSECS 11644473600000000Ui64

    FILETIME ft;
    unsigned __int64 tmpres = 0;

    GetSystemTimeAsFileTime(&ft);
    tmpres |= ft.dwHighDateTime;
    tmpres <<= 32;
    tmpres |= ft.dwLowDateTime;
    tmpres /= 10; /*convert into microseconds*/
    /*converting file time to unix epoch*/
    tmpres -= DELTA_EPOCH_IN_MICROSECS;

    return tmpres / 1000;
#else
    struct timeval tp;

    gettimeofday(&tp, 0);

    return static_cast<uint64_t>(tp.tv_sec * 1000 + tp.tv_usec / 1000);
#endif
}

uint64_t getUpTimeMilliseconds(bool coarse)
{
#ifdef _MSC_VER
    return GetTickCount64();
#else
    struct timespec tp;

    if (clock_gettime(coarse ? CLOCK_MONOTONIC_COARSE : CLOCK_MONOTONIC, &tp) < 0)
    {
        // can not read system monotonic timer
        // i even don't know what to do here
        return 0;
    }
    return static_cast<uint64_t>(tp.tv_sec * 1000 + tp.tv_nsec / 1000000);
#endif
}

uint64_t getUpTimeSeconds(bool coarse)
{
#ifdef _MSC_VER
    return GetTickCount64() / 1000;
#else
    struct timespec tp;

    if (clock_gettime(coarse ? CLOCK_MONOTONIC_COARSE : CLOCK_MONOTONIC, &tp) < 0)
    {
        // can not read system monotonic timer
        // i even don't know what to do here
        return 0;
    }
    return static_cast<uint64_t>(tp.tv_sec);
#endif
}

std::string i2ostr(int value)
{
    char buf[128];

    sprintf(buf, "%d", value);

    return buf;
}

std::string u2ostr(unsigned int value)
{
    char buf[128];

    sprintf(buf, "%u", value);

    return buf;
}

std::string i64to_ostr(int64_t value)
{
    char buf[128];

#ifdef _MSC_VER
    _i64toa(value, buf, 10);
#else
    sprintf(buf, "%" PRIi64, value);
#endif
    return buf;
}

std::string i64to_sstr(int64_t value)
{
    char buf[128];

#ifdef _MSC_VER
    _i64toa(value, buf, 10);
#else
    sprintf(buf, "%" PRIi64, value);
#endif
    return buf;
}

std::string u64to_ostr(uint64_t value)
{
    char buf[128];

#ifdef _MSC_VER
    _ui64toa(value, buf, 10);
#else
    sprintf(buf, "%" PRIu64, value);
#endif
    return buf;
}

std::string d2ostr(double value)
{
    char buf[128];

    sprintf(buf, "%f", value);

    return buf;
}

std::string short2hex(int i)
{
    static const char* hex = "0123456789ABCDEF";
    std::string s;

    s.reserve(16);
    for (int n = 12; n >= 0; n -= 4)
    {
        s += hex[(i >> n) & 0xf];
    }
    return s;
}

std::string deSQLEscapeStr(const std::string& str)
{
    std::string n;

    n.reserve(str.length());

    for (char c : str)
    {
        switch (c)
        {
            case '\'':
                n += "''";
                break;
                //        case '%':
                //            n+="%%'";
                //            break;
            default:
                n += c;
        }
    }
    return n;
}

#ifdef _MSC_VER
int slprintf(char* buffer, size_t count, const char* fmt, ...)
{
    va_list ap;
    int ret;

    va_start(ap, fmt);
    ret = _vsnprintf(buffer, count - 1, fmt, ap);
    if (ret < 0)
        buffer[count - 1] = '\0';
    va_end(ap);
    return ret;
}
#else
#define slprintf snprintf
#endif

int64_t ostr2int64(const char* str)
{
    if (!str)
        return 0;

#ifdef _MSC_VER
    return _atoi64(str);
#else
    return strtoll(str, NULL, 10);
#endif
}

int64_t ostr2int64(std::string_view str)
{
    if (str.empty())
        return 0;

    int64_t val = 0;
    auto [ptr, ec] = std::from_chars(str.data(), str.data() + str.size(), val);
    if (ec != std::errc{})
        return 0;

    return val;
}

uint64_t ostr2uint64(std::string_view str)
{
    if (str.empty())
        return 0;

    uint64_t val = 0;
    auto [ptr, ec] = std::from_chars(str.data(), str.data() + str.size(), val);
    if (ec != std::errc{})
        return 0;

    return val;
}

static Uint32 __de_heapSize = 0;

#ifdef HAVE_WINDOWS_H
extern HANDLE _crtheap;
#endif

unsigned int deGetHeapSize(bool update)
{
    if (update)
    {
#ifdef _MSC_VER
        // PROCESS_HEAP_ENTRY pHeapEntry;

        unsigned long totalBytes = 0;
        // unsigned long committedBytes = 0;
        // unsigned long uncommittedBytes = 0;

#if 0
        HANDLE heaps[ 64 ];  // a max size of 20 heaps should suffice
        DWORD numHeaps = GetProcessHeaps( 64, heaps );

        for (unsigned int i=0; i<numHeaps; i++)
        {
            if (HeapLock(heaps[i]))
            {
                // Initialize data members of PROCESS_HEAP_ENTRY to Zero.
                ZeroMemory(&pHeapEntry,sizeof(pHeapEntry));
                pHeapEntry.lpData = NULL;
                while (BOOL bWalk = HeapWalk(heaps[i], &pHeapEntry))
                {
                    if (pHeapEntry.wFlags & PROCESS_HEAP_ENTRY_BUSY)
                    {
                        totalBytes += pHeapEntry.cbData + pHeapEntry.cbOverhead;
                    }
                    /*
                    					if (pHeapEntry.wFlags & PROCESS_HEAP_REGION) {
                    						totalBytes += pHeapEntry.Region.dwCommittedSize;
                    					}
                    */
                }
                HeapUnlock(heaps[i]);
            }
        }
#endif
        __de_heapSize = totalBytes;
#else
#ifdef HAVE_MALLOC_H
        /*
                struct mallinfo mi = mallinfo();

                __de_heapSize = mi.uordblks;
        */
#endif
#endif
    }
    return __de_heapSize;
}

#ifndef _MSC_VER
void deSleep(unsigned int ms)
{
#ifdef HAVE_USLEEP
    usleep(ms * 1000);
#else
    BLABLA
#endif
}
#endif

bool deFileToString(FILE* f, std::string& s)
{
    char buf[4096];
    size_t avail;

    do
    {
        avail = fread(buf, 1, sizeof(buf), f);
        if (avail > 0)
        {
            s.append(buf, avail);
        }
        else if (ferror(f))
            return false;
    } while (avail == sizeof(buf));

    return true;
}

bool deFileToString(const std::string& filename, std::string& s)
{
    FILE* f = fopen(filename.c_str(), "r");
    if (!f)
        return false;

    bool r = deFileToString(f, s);
    fclose(f);

    return r;
}

static size_t block2hex(std::string& out, const void* data, unsigned long size, unsigned long addr, unsigned int row_width)
{
    static const char* hex = "0123456789abcdef";
    char buf[128];

    if (!data)
        return 0;

    size_t out_len = out.length();

    if (size > row_width)
        size = row_width;

    int r_ = sprintf(buf, "%06lx", addr);
    if (r_ <= 0)
        return 0;
    out.append(buf, static_cast<size_t>(r_));
    out += ": "sv;

    for (unsigned int i = 0; i < row_width; i++)
    {
        if (i < size)
        {
            if (i)
                out += (i % 8) ? " "sv : "  "sv;

            unsigned char c = (reinterpret_cast<const unsigned char*>(data))[i];
            out += hex[(c >> 4)];
            out += hex[c & 15];
        }
        else
        {
            out += (i % 8) ? "   "sv : "    "sv;
        }
    }

    out += " "sv;

    for (unsigned int i = 0; i < size; i++)
    {
        if ((i % 8) == 0)
            out += " "sv;

        char c = reinterpret_cast<const char*>(data)[i];
        if (isprint(c))
        {
            out += c;
        }
        else
        {
            out += '.';
        }
    }
    return out.length() - out_len;
}

std::string block2hex(const void* data, unsigned long size, unsigned long addr, unsigned int row_width)
{
    std::string s;

    if (size > row_width)
        size = row_width;

    // "aaaaaa: 00 00 00 00 00 00 00 00  00 00 ... ........ .."
    s.reserve(6 + 1 + row_width * 3 + (row_width / 8) + 1 + size + (size / 8) + 8);

    block2hex(s, data, size, addr, row_width);

    return s;
}

void memory2dump(const void* data,
    unsigned long size,
    unsigned long start_addr,
    unsigned int row_width,
    std::function<bool(unsigned long, std::string&&)> reader)
{
    if (!data || !size || !row_width || !reader)
        return;
    const char* p = reinterpret_cast<const char*>(data);
    const char* pend = p + size;
    unsigned long addr = start_addr;

    while (p < pend)
    {
        unsigned long bsize = static_cast<unsigned long>(pend - p);
        bsize = bsize > row_width ? row_width : bsize;

        if (!reader(addr, block2hex(reinterpret_cast<const void*>(p), bsize, addr, row_width)))
            break;
        addr += row_width;
        p += row_width;
    }
}

std::string memory2dump(
    std::string prefix, const void* data, unsigned long size, unsigned long start_addr, unsigned int row_width)
{
    std::string s;

    if (!data || !size || !row_width)
        return prefix;

    unsigned long num_rows = 1 + ((size - 1) / row_width);
    unsigned long row_bytes = 6 + 1 + row_width * 3 + (row_width / 8) + 1 + row_width + (row_width / 8);

#ifdef HAVE_WINDOWS_H
    auto crlf = "\r\n"sv;
#else
    auto crlf = "\n"sv;
#endif

    s.reserve(prefix.length() + crlf.length() + num_rows * (row_bytes + crlf.length()));
    s += prefix;
    s += crlf;

    const char* p = reinterpret_cast<const char*>(data);
    const char* pend = p + size;
    unsigned long addr = start_addr;

    while (p < pend)
    {
        unsigned long bsize = static_cast<unsigned long>(pend - p);
        bsize = bsize > row_width ? row_width : bsize;

        block2hex(s, reinterpret_cast<const void*>(p), bsize, addr, row_width);
        s += crlf;

        addr += row_width;
        p += row_width;
    }

    return s;
}
