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

NSTEST(EPOCH_TO_ISO8601)
{
    std::string s = epochms2utc8601_str(1748875393893);
    NSCHECK(s == "2025-06-02T14:43:13.893Z");

    s = epoch2utc8601_str(1748875393);
    NSCHECK(s == "2025-06-02T14:43:13Z");

    return 0;
}

NSTEST(ISO8601_TO_EPOCH)
{
    {
        time_t r;
        NSCHECK(date8601_to_epoch(r, "2026-01-19T12:15:55+03:00") && r == 1768814155);
    }
    {
        // считаем что это локальная зона
        time_t r;
#ifdef _MSC_VER
        int64_t tzshift = _timezone;
#else
        int64_t tzshift = timezone;
#endif
        NSCHECK(date8601_to_epoch(r, "2026-01-19T12:15:55") && r == (1768814155 + tzshift + 10800));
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
        time_t r;
#ifdef _MSC_VER
        int64_t tzshift = _timezone;
#else
        int64_t tzshift = timezone;
#endif
        NSCHECK(dtvr2epoch(r, "20260119121555") && r == (1768814155 + tzshift + 10800));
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
