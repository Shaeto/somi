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

#include <somi/utils/schedule.h>
#include <somi/utils/strutil.h>
#include <string>
#include <algorithm>
#include <stdexcept>
#include <vector>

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

namespace util
{

SchedulePart::SchedulePart(unsigned int min_value, unsigned int max_value, unsigned int max_value_step)
{
    if (min_value >= max_value)
        throw std::invalid_argument("invalid min/max values");

    if (max_value_step == 0)
        max_value_step = min_value == 0 ? max_value - 1 : max_value;

    m_min_value = min_value;
    m_max_value = max_value;
    m_max_value_step = max_value_step;

    m_schedule_map.reserve(m_max_value + 1);
    std::fill(m_schedule_map.begin(), m_schedule_map.end(), 0);

    m_step = 1;
}

SchedulePart::~SchedulePart()
{
}

void SchedulePart::clear()
{
    m_step = 1;
    std::fill(m_schedule_map.begin(), m_schedule_map.end(), 0);
}

void SchedulePart::from_cron(const std::string& s)
{
    std::string point;

    {
        std::smatch sm;
        std::regex e("^([^\\/]+)(\\/[1-9]?\\d)?$");

        std::regex_match(s, sm, e);

        if (!sm.size())
        {
            throw std::invalid_argument("part " + s + " is not valid");
        }
        if (sm.size() == 3 && sm[2].str().length())
        {
            int step = std::stoi(sm[2].str().substr(1));
            if (step <= 0 || static_cast<unsigned int>(step) > m_max_value_step)
            {
                throw std::invalid_argument(
                    "freq part (" + sm[2].str() + ") is not valid (<=0 or >=" + std::to_string(m_max_value_step) + ")");
            }
            m_step = static_cast<unsigned int>(step);
        }
        point = sm[1].str();
    }

    if (point == "*")
    {
        for (unsigned int pi = m_min_value; pi <= m_max_value; pi += m_step)
        {
            m_schedule_map[pi] = 1;
        }
    }
    else
    {
        somi::strutil::Tokenizer tkz(point, ",");

        std::smatch sm;
        std::regex e("^([1-9]?\\d)(-[1-9]?\\d)?$");

        while (tkz.nextToken())
        {
            std::string str(tkz.getToken());

            std::regex_match(str, sm, e);

            if (!sm.size())
            {
                throw std::invalid_argument("part " + s + " is not valid (" + str + ")");
            }

            int p1 = std::stoi(sm[1].str());
            if (p1 < 0 || static_cast<unsigned int>(p1) < m_min_value)
            {
                throw std::invalid_argument("part1 " + s + " is not valid (" + str + " < " + std::to_string(m_min_value) + ")");
            }
            if (static_cast<unsigned int>(p1) > m_max_value)
            {
                throw std::invalid_argument("part1 " + s + " is not valid (" + str + " < " + std::to_string(m_max_value) + ")");
            }

            if (sm.size() == 3 && sm[2].str().length())
            {
                int p2 = std::stoi(sm[2].str().substr(1));

                if (p2 < 0 || static_cast<unsigned int>(p2) < m_min_value)
                {
                    throw std::invalid_argument(
                        "part2 " + s + " is not valid (" + str + " < " + std::to_string(m_min_value) + ")");
                }
                if (static_cast<unsigned int>(p2) > m_max_value)
                {
                    throw std::invalid_argument(
                        "part2 " + s + " is not valid (" + str + " < " + std::to_string(m_max_value) + ")");
                }
                if (p2 < p1)
                {
                    throw std::invalid_argument(
                        "part2 " + s + " is not valid (" + std::to_string(p2) + " < " + std::to_string(p1) + ")");
                }
                for (unsigned int pi = static_cast<unsigned int>(p1); pi <= static_cast<unsigned int>(p2); pi += m_step)
                {
                    m_schedule_map[pi] = 1;
                }
            }
            else
            {
                m_schedule_map[static_cast<unsigned int>(p1)] = 1;
            }
        }
    }
}

bool SchedulePart::check(unsigned int value) const
{
    if (value < m_min_value || value > m_max_value)
        return false;

    return m_schedule_map[value] > 0;
}

Schedule::Schedule()
: m_schedule_minute(0, 59, 30)
, m_schedule_hour(0, 23, 12)
, m_schedule_day(1, 31)
, m_schedule_month(1, 12)
, m_schedule_dayofweek(0, 6)
{
    m_valid = false;
}

void Schedule::clear()
{
    m_schedule_minute.clear();
    m_schedule_hour.clear();
    m_schedule_day.clear();
    m_schedule_month.clear();
    m_schedule_dayofweek.clear();
    m_valid = false;
}

bool Schedule::check(unsigned int minute, unsigned int hour, unsigned int day, unsigned int month, unsigned int dayofweek) const
{
    if (!m_valid)
        return false;

    if (!m_schedule_minute.check(minute))
        return false;

    if (!m_schedule_hour.check(hour))
        return false;

    if (!m_schedule_day.check(day))
        return false;

    if (!m_schedule_month.check(month))
        return false;

    if (!m_schedule_dayofweek.check(dayofweek))
        return false;

    return true;
}

ScheduleCron::ScheduleCron(const std::string& s) : Schedule(), m_expression(s)
{
    somi::strutil::Tokenizer tkz(s, " ");

    if (!tkz.nextToken())
    {
        throw std::invalid_argument("failed to parse minutes part of the schedule: " + s);
    }
    m_schedule_minute.from_cron(std::string(tkz.getToken()));

    if (!tkz.nextToken())
    {
        throw std::invalid_argument("failed to parse hours part of the schedule: " + s);
    }
    m_schedule_hour.from_cron(std::string(tkz.getToken()));

    if (!tkz.nextToken())
    {
        throw std::invalid_argument("failed to parse day of month part of the schedule: " + s);
    }
    m_schedule_day.from_cron(std::string(tkz.getToken()));

    if (!tkz.nextToken())
    {
        throw std::invalid_argument("failed to parse month part of the schedule: " + s);
    }
    m_schedule_month.from_cron(std::string(tkz.getToken()));

    if (!tkz.nextToken())
    {
        throw std::invalid_argument("failed to parse day of week part of the schedule: " + s);
    }
    std::string dow(tkz.getToken());
    if (dow == "7")
        dow = "0";

    m_schedule_dayofweek.from_cron(dow);

    m_valid = true;
}

}
}