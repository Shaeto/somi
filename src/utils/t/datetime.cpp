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
        // считаем что это UTC
        time_t r;
        NSCHECK(date8601_to_epoch(r, "2026-01-19T12:15:55") && r == 1768824955);
    }
    {
        time_t r;
        NSCHECK(date8601_to_epoch(r, "2026-01-19T09:15:55-0000") && r == 1768814155);
    }
    {
        time_t r;
        NSCHECK(date8601_to_epoch(r, "1926-01-19T12:15:55+0200") && r == -1386942245);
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
