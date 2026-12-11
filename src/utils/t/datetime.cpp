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

#include <somi/tests/test.h>
#include <somi/utils/utils.h>
#include <stdint.h>
#include <time.h>
#include <string>
#include <ctime>
#include <system_error>

static bool get_local_utc_offset_seconds(std::int64_t& offset_seconds) noexcept
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm local_tm{};

    if (localtime_r(&tt, &local_tm) == nullptr)
    {
        return false;
    }

    offset_seconds = local_tm.tm_gmtoff;
    return true;
}

NSTEST(EPOCH_TO_ISO8601)
{
    std::string s = epochms2utc8601_str(1748875393893);
    NSCHECK(s == "2025-06-02T14:43:13.893Z");

    s = epoch2utc8601_str(1748875393);
    NSCHECK(s == "2025-06-02T14:43:13Z");

    s = epoch2local8601_str(1748875393);
    NSCHECK(!s.empty());

    return 0;
}

NSTEST(ISO8601_TO_EPOCH)
{
    {
        time_t r;
        NSCHECK(date8601_to_epoch(r, "2026-01-19T12:15:55+03:00") && r == 1768814155);
    }
    {
        // вычисляем для UTC
        time_t r;
        NSCHECK(date8601_to_epoch(r, "2026-01-19T12:15:55", true) && r == 1768824955);
    }
    {
        // вычисляем исходя из предположения что время в локальной зоне
        time_t r;
        std::int64_t tzshift;
        NSCHECK(get_local_utc_offset_seconds(tzshift));
        NSCHECK(date8601_to_epoch(r, "2026-01-19T12:15:55", false) && r == (1768824955 - tzshift));
    }
    {
        time_t r;
        NSCHECK(date8601_to_epoch(r, "2026-01-19T09:15:55+00:00") && r == 1768814155);
    }
    {
        time_t r;
        NSCHECK(date8601_to_epoch(r, "1926-01-19T12:15:55+02:00") && r == -1386942245);
    }

    return 0;
}

NSTEST(DICOM_DT_TO_EPOCH)
{
    {
        time_t r;
        NSCHECK(dtvr2epoch(r, "20260119121555+0300") && r == 1768814155);
    }
    {
        // вычисляем для локальной зоны
        time_t r;
        std::int64_t tzshift;
        NSCHECK(get_local_utc_offset_seconds(tzshift));
        NSCHECK(dtvr2epoch(r, "20260119121555") && r == (1768824955 - tzshift));
    }
    {
        time_t r;
        NSCHECK(dtvr2epoch(r, "20260119091555-0000") && r == 1768814155);
    }
    {
        time_t r;
        NSCHECK(dtvr2epoch(r, "19260119121555+0200") && r == -1386942245);
    }

    return 0;
}
