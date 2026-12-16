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

#ifndef NSSOMI_SOMI_UTILS_H
#define NSSOMI_SOMI_UTILS_H

#include <somi/config.h> /* make sure OS specific configuration is included first */

#include <dcmtk/oflog/oflog.h>
#include <dcmtk/ofstd/oftypes.h>

#ifdef HAVE_WINDOWS_H
#include <windows.h>
#define snprintf _snprintf
#else
#define TCHAR char
#endif
#ifndef MAXPATHLEN

#define MAXPATHLEN 1024

#endif

#ifdef HAVE_INTTYPES_H
#include <inttypes.h>
#endif

#include <functional>

class OFDate;

bool createGUID(std::string& uuid);
std::string createGUID(void);

unsigned int deGetHeapSize(bool update = false);

int64_t dayNumber(unsigned int year, unsigned int month, unsigned int day, bool gregorian = false);
int64_t dayNumber(OFDate* date, bool gregorian = false);
// convert day number into date
void dayDate(int n, OFDate* date, bool gregorian = false);

// convert dicom DT to UTC
// если empty_zone_utc - true, зона считается UTC если false то берется локальная
bool dtvr2epoch(time_t& r, const std::string& dt, bool empty_zone_utc = false);

uint64_t getTimeMilliseconds();
uint64_t getUpTimeMilliseconds(bool coarse = true);
uint64_t getUpTimeSeconds(bool coarse = true);

// formats epoch sec timestamp dt UTC as YYYY-mm-dd hh:mm:ss[zone]
std::string epoch2localtime_str(const time_t dt, bool showTimeZone = false);

// formats epoch sec timestamp dt UTC as YYYY-mm-dd hh:mm:ss (UTC)
std::string epoch2utctime_str(const time_t dt, bool showTimeZone = false);

// formats epoch ms timestamp dt as required by ISO 8601 (YYYYmmddTHHMMSS.SSSz) using local time zone
std::string epochms2local8601_str(time_t dt);
// formats epoch sec timestamp dt as required by ISO 8601 (YYYYmmddTHHMMSS.SSSz)using local time zone
std::string epoch2local8601_str(time_t dt);

// formats epoch ms timestamp dt as required by ISO 8601 (YYYYmmddTHHMMSS.SSSz) using UTC
std::string epochms2utc8601_str(time_t dt);
// formats epoch sec timestamp dt as required by ISO 8601 (YYYYmmddTHHMMSS.SSSz) using UTC
std::string epoch2utc8601_str(time_t dt);

bool dt_or_da_to_epoch(time_t& r, const std::string& dt, bool empty_zone_utc = false);
bool dicom_age_to_seconds(uint64_t& r, const std::string& as);
bool date8601_to_epoch(time_t& r, const std::string& dt, bool empty_zone_utc = false);

std::string i2ostr(int value);
std::string u2ostr(unsigned int value);
std::string i64to_ostr(int64_t value);
std::string i64to_sstr(int64_t value);
std::string u64to_ostr(uint64_t value);
std::string d2ostr(double value);
std::string short2hex(int i);
int64_t ostr2int64(std::string_view str);
uint64_t ostr2uint64(std::string_view str);

std::string deSQLEscapeStr(const std::string& str);

#ifdef _MSC_VER
#define deSleep Sleep
#else
void deSleep(unsigned int ms);
#endif

#ifdef HAVE_PROTOTYPE_STRCASECMP
#define STRCOMPARE_NOCASE strcasecmp
#elif defined(HAVE_PROTOTYPE__STRICMP)
#define STRCOMPARE_NOCASE _stricmp
#else
#define STRCOMPARE_NOCASE strcmp
#endif

#ifdef HAVE_PROTOTYPE_STRNCASECMP
#define STRCOMPARE_NOCASE_LEN strncasecmp
#elif defined(HAVE_PROTOTYPE__STRICMP)
#define STRCOMPARE_NOCASE_LEN _strnicmp
#else
#define STRCOMPARE_NOCASE_LEN strncmp
#endif

#define MBYTES(x) (x * 1024 * 1024)
#define GBYTES(x) (MBYTES(x) * 1024)

// date/time defines
#define HOURs(x) (x * 60 * 60)
#define DAYs(x) (x * 24 * 60 * 60)
#define WEEKs(x) (x * 7 * 24 * 60 * 60)

#define SCR_GAUGE_INIT(n, s, m) [[maybe_unused]] size_t scr_gauge_index##n = s, scr_gauge_pos##n = 0, scr_gauge_max##n = m
#define SCR_GAUGE_UPDATE(n, d)                                                \
    scr_gauge_index##n += d;                                                  \
    size_t scr_gauge_npos##n = (scr_gauge_index##n * 100) / scr_gauge_max##n; \
    if (scr_gauge_npos##n != scr_gauge_pos##n)                                \
    {                                                                         \
        scr_gauge_pos##n = scr_gauge_npos##n;                                 \
        printf("\r%02" PRIu64 "%% ...", scr_gauge_pos##n);                    \
        fflush(stdout);                                                       \
    }

#ifndef UNUSED
#define UNUSED(x) (void) (x)
#endif

#if defined(_MSC_VER) && (_MSC_VER < 1900)
#ifndef PRId64
#define PRId64 "I64d"
#define PRIi64 "I64i"
#define PRIx64 "I64x"
#define PRIu64 "I64u"
#define PRIo64 "I64o"
#endif
#endif

#ifdef _MSC_VER
#define SIZE_T_FMT "Iu"
#define SSIZE_T_FMT "Id"
#else
#define SIZE_T_FMT "zu"
#define SSIZE_T_FMT "zd"
#endif

bool deFileToString(FILE* f, std::string& s);
bool deFileToString(const std::string& filename, std::string& s);

#ifdef __GNUC__
// #define min(a, b) a <? b
// #define max(a, b) a >? b
// #define min(X,Y) ((X) < (Y) ? (X) : (Y))
// #define max(X,Y) ((X) > (Y) ? (X) : (Y))
#endif

std::string block2hex(const void* data, unsigned long size, unsigned long addr, unsigned int row_width);

// produces memory dump as sequence of strings containing hex numbers and printable characters
void memory2dump(const void* data,
    unsigned long size,
    unsigned long start_addr,
    unsigned int row_width,
    std::function<bool(unsigned long, std::string&&)> reader);

// produces memory dump as a string of lines containing hex numbers and printable characters
std::string memory2dump(
    std::string prefix, const void* data, unsigned long size, unsigned long start_addr, unsigned int row_width);

#endif
