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