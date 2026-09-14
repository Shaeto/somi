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

#ifndef NSSOMI_SCHEDULE_H
#define NSSOMI_SCHEDULE_H

#include <cstdint>
#include <utility>
#include <vector>
#include <string>

namespace somi
{
namespace util
{

class SchedulePart
{
public:
    SchedulePart(unsigned int min_value, unsigned int max_value, unsigned int max_value_step = 0);
    ~SchedulePart();

    void from_cron(const std::string& s);
    void clear();

    bool check(unsigned int value) const;

protected:
private:
    unsigned int m_min_value;
    unsigned int m_max_value;
    unsigned int m_max_value_step;

    std::vector<uint8_t> m_schedule_map;
    unsigned int m_step;
};

class Schedule
{
public:
    Schedule();

    void clear();

    bool is_valid() const
    {
        return m_valid;
    }

    bool check(unsigned int minute, unsigned int hour, unsigned int day, unsigned int month, unsigned int dayofweek) const;

protected:
    bool m_valid;

    SchedulePart m_schedule_minute;
    SchedulePart m_schedule_hour;
    SchedulePart m_schedule_day;
    SchedulePart m_schedule_month;
    SchedulePart m_schedule_dayofweek;

private:
};

class ScheduleCron : public Schedule
{
public:
    ScheduleCron()
    {
    }

    ScheduleCron(const std::string& s);

    operator std::string() const
    {
        return m_expression;
    }

private:
    std::string m_expression;
};

}
}
#endif