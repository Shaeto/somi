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

#ifndef NSSOMI_FUTURE_H
#define NSSOMI_FUTURE_H

#include <vector>
#include <chrono>
#include <cmath>

namespace somi
{

namespace condition
{

class Event
{
public:
    // default constructor produces infinite Event
    Event()
    {
        m_begin = INT64_MIN;
        m_end = INT64_MAX;
    }

    Event(int64_t begin, int64_t end)
    {
        m_begin = begin;
        m_end = end;

        if (m_end < m_begin)
        {
            m_begin = INT64_MIN;
            m_end = INT64_MIN;
        }
    }

    Event(const Event& that)
    {
        m_begin = that.m_begin;
        m_end = that.m_end;
    }

    Event& operator=(const Event&) = default;

    int64_t begin() const
    {
        return m_begin;
    }

    int64_t end() const
    {
        return m_end;
    }

    Event& end(int64_t end)
    {
        m_end = end;

        return *this;
    }

    Event& empty()
    {
        m_begin = INT64_MIN;
        m_end = INT64_MIN;

        return *this;
    }

    bool is_infinite() const
    {
        return (m_begin == INT64_MIN && m_end == INT64_MAX) ? true : false;
    }

    uint64_t length() const
    {
        return static_cast<uint64_t>(m_end - m_begin + 1);
    }

    bool is_empty() const
    {
        return (m_end < m_begin || (m_begin == INT64_MIN && m_end == INT64_MIN)) ? true : false;
    }

    Event intersect(const Event& p) const
    {
        if (is_empty() || p.is_empty())
            return Event().empty();

        if (p.m_begin > m_end)
            return Event().empty();

        if (p.m_end < m_begin)
            return Event().empty();

        int64_t tbegin, tend;

        tbegin = p.m_begin >= m_begin ? p.m_begin : m_begin;
        tend = p.m_end <= m_end ? p.m_end : m_end;

        return Event(tbegin, tend);
    }

    bool contains(time_t t) const
    {
        if (is_empty())
            return false;

        return (t >= m_begin && t <= m_end) ? true : false;
    }

    inline bool operator<(const Event& p) const
    {
        return (m_begin < p.m_begin);
    }

private:
    int64_t m_begin, m_end;
};

// sorted list of the **NOT** intersecting Events
class Events
{
public:
    Events()
    {
    }
    Events(bool v)
    {
        if (v)
            infinite();
    }
    /*
     Event(const Events& that) : m_events(that.m_events) { }
     Event(Events&& that) noexcept : m_events(std::move(that.m_events)) { }
     Events& operator=(const deFuture::Events& that) {
     m_events = that.m_events;
     return *this;
     }
     */
    virtual ~Events()
    {
    }

    Events& infinite()
    {
        if (m_events.size())
            m_events.clear();

        m_events.emplace_back();

        return *this;
    }

    bool is_infinite() const
    {
        return (m_events.size() == 1 && m_events[0].is_infinite()) ? true : false;
    }

    void intersect(const Events& e)
    {
        std::vector<Event> events;

        for (const auto& a : m_events)
        {
            for (const auto& b : e.m_events)
            {
                Event p = a.intersect(b);
                if (!p.is_empty())
                    events.push_back(p);
            }
        }
        m_events = events;
    }

    void combine(const Events& e)
    {
        std::copy(e.m_events.cbegin(), e.m_events.cend(), std::back_inserter(m_events));
        std::sort(m_events.begin(), m_events.end());

        std::vector<Event> events;
        Event p;
        p.empty();

        bool i = false;
        for (const auto& a : m_events)
        {
            if (!i)
            {
                p = a;
                i = true;
            }
            else
            {
                if (!a.is_empty())
                {
                    if (a.begin() <= p.end())
                    {
                        p.end(a.end());
                    }
                    else
                    {
                        events.push_back(p);
                        p = a;
                    }
                }
            }
        }
        if (!p.is_empty())
        {
            events.push_back(p);
        }
        m_events = events;
    }

    void invert()
    {
        std::vector<Event> events;

        if (is_empty())
        {
            events.emplace_back();
        }
        else if (is_infinite()) {}
        else
        {
            int64_t low_begin = INT64_MIN;
            for (const auto& a : m_events)
            {
                if (a.is_empty()) {}
                else if (a.is_infinite())
                {
                    events.clear();
                    break;
                }
                else
                {
                    int64_t low_end = a.begin();
                    int64_t low_len = low_end - low_begin;
                    if (low_len > 0)
                    {
                        events.emplace_back(low_begin, low_end - 1);
                    }
                    low_begin = a.end();
                    if (low_begin == INT64_MAX)
                        break;
                    low_begin++;
                }
            }
            if (low_begin != INT64_MAX)
                events.emplace_back(low_begin, INT64_MAX);
        }
        m_events = events;
    }

    bool is_empty() const
    {
        return m_events.size() == 0 || (m_events.size() == 1 && m_events[0].is_empty());
    }

    bool is_adventure_time(time_t t) const
    {
        for (const auto& a : m_events)
        {
            if (a.begin() > t)
                break;

            if (a.contains(t))
                return true;
        }

        return false;
    }

    bool get_next_adventure_time(time_t c, time_t& n) const
    {
        for (const auto& a : m_events)
        {
            if (a.end() < c)
                continue;

            if (a.begin() < c)
            {
                n = c;
            }
            else
            {
                n = a.begin();
            }
            return true;
        }

        return false;
    }

    Events operator&&(const Events& b) const
    {
        Events a = *this;
        a.intersect(b);
        return a;
    }

    Events operator||(const Events& b) const
    {
        Events a = *this;
        a.combine(b);
        return a;
    }

    Events operator!() const
    {
        Events a = *this;
        a.invert();
        return a;
    }

protected:
    std::vector<Event> m_events;
};

class Hours : public Events
{
public:
    Hours()
    {
    }
    bool get_day_begin(time_t start_time, time_t& r) const
    {
        struct tm t;
#ifdef _MSC_VER
        if (localtime_s(&t, &start_time) != 0)
            return false;
#else
        if (!localtime_r(&start_time, &t))
            return false;
#endif

        t.tm_hour = 0;
        t.tm_min = 0;
        t.tm_sec = 0;
        t.tm_wday = t.tm_yday = 0;
        t.tm_isdst = -1;

        r = mktime(&t);

        return true;
    }

    Events& Less(unsigned int a, time_t start_time, time_t end_time)
    {
        if (a == 0)
            return *this;

        time_t s1;
        if (!get_day_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1, s1 + a - 1);

            s1 += 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& LessEq(unsigned int a, time_t start_time, time_t end_time)
    {
        time_t s1;
        if (!get_day_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1, s1 + a);

            s1 += 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Greater(unsigned int a, time_t start_time, time_t end_time)
    {
        if (a >= (24 * 60 * 60 - 1))
            return *this;

        time_t s1;
        if (!get_day_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1 + a + 1, s1 + 24 * 60 * 60 - 1);

            s1 += 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& GreaterEq(unsigned int a, time_t start_time, time_t end_time)
    {
        if (a > (24 * 60 * 60 - 1))
            return *this;

        time_t s1;
        if (!get_day_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1 + a, s1 + 24 * 60 * 60 - 1);

            s1 += 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Equal(unsigned int a, time_t start_time, time_t end_time)
    {
        if (a > (24 * 60 * 60 - 1))
            return *this;

        time_t s1;
        if (!get_day_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1 + a, s1 + a + 1 * 60);

            s1 += 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& NotEqual(unsigned int a, time_t start_time, time_t end_time)
    {
        if (a > (24 * 60 * 60 - 1))
            return *this;

        time_t s1;
        if (!get_day_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1, s1 + a - 1);
            m_events.emplace_back(s1 + a + 1 * 60, s1 + 24 * 60 * 60 - 1);

            s1 += 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& InRange(unsigned int a, unsigned int b, time_t start_time, time_t end_time)
    {
        if (a > (24 * 60 * 60 - 1))
            return *this;

        time_t s1;
        if (!get_day_begin(start_time, s1))
            return *this;

        if (b < a)
        {
            b += 24 * 60 * 60;
        }

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1 + a, s1 + b);

            s1 += 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& OutRange(unsigned int a, unsigned int b, time_t start_time, time_t end_time)
    {
        if (a == 0 && b > (24 * 60 * 60 - 1))
            return *this;

        time_t s1;
        if (!get_day_begin(start_time, s1))
            return *this;

        if (b < a)
        {
            b += 24 * 60 * 60;
        }

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1, s1 + a - 1);
            m_events.emplace_back(s1 + b + 1, s1 + 24 * 60 * 60 - 1);

            s1 += 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }
};

class WDays : public Events
{
public:
    WDays(){};

    bool get_week_begin(time_t start_time, time_t& r) const
    {
        struct tm t;
#ifdef _MSC_VER
        if (localtime_s(&t, &start_time) != 0)
            return false;
#else
        if (!localtime_r(&start_time, &t))
            return false;
#endif

        int cur_wday = ((t.tm_wday + 6) % 7) + 1;

        t.tm_hour = 0;
        t.tm_min = 0;
        t.tm_sec = 0;
        t.tm_wday = t.tm_yday = 0;

        t.tm_isdst = -1;

        r = mktime(&t);

        r -= (cur_wday - 1) * 24 * 60 * 60;

        return true;
    }

    Events& Less(unsigned int a, time_t start_time, time_t end_time)
    {
        if (a == 1)
            return *this;

        time_t s1;
        if (!get_week_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1, s1 + a * 24 * 60 * 60 - 1);

            s1 += 7 * 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& LessEq(unsigned int a, time_t start_time, time_t end_time)
    {
        time_t s1;
        if (!get_week_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1, s1 + (a + 1) * 24 * 60 * 60 - 1);

            s1 += 7 * 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Greater(unsigned int a, time_t start_time, time_t end_time)
    {
        if (a >= 7)
            return *this;

        time_t s1;
        if (!get_week_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1 + a * 24 * 60 * 60, s1 + 7 * 24 * 60 * 60 - 1);

            s1 += 7 * 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& GreaterEq(unsigned int a, time_t start_time, time_t end_time)
    {
        if (a > 7)
            return *this;

        time_t s1;
        if (!get_week_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1 + (a - 1) * 24 * 60 * 60, s1 + 7 * 24 * 60 * 60 - 1);

            s1 += 7 * 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Equal(unsigned int a, time_t start_time, time_t end_time)
    {
        time_t s1;
        if (!get_week_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1 + (a - 1) * 24 * 60 * 60, s1 + a * 24 * 60 * 60 - 1);

            s1 += 7 * 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& NotEqual(unsigned int a, time_t start_time, time_t end_time)
    {
        time_t s1;
        if (!get_week_begin(start_time, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1, s1 + (a - 1) * 24 * 60 * 60 - 1);
            m_events.emplace_back(s1 + (a + 1) * 24 * 60 * 60, s1 + 7 * 24 * 60 * 60 - 1);

            s1 += 7 * 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& InRange(unsigned int a, unsigned int b, time_t start_time, time_t end_time)
    {
        time_t s1;
        if (!get_week_begin(start_time, s1))
            return *this;

        if (b < a)
        {
            b += 7;
        }

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1 + (a - 1) * 24 * 60 * 60, s1 + b * 24 * 60 * 60 - 1);

            s1 += 7 * 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& OutRange(unsigned int a, unsigned int b, time_t start_time, time_t end_time)
    {
        if (a <= 1 && b >= 7)
            return *this;

        time_t s1;
        if (!get_week_begin(start_time, s1))
            return *this;

        if (b < a)
        {
            b += 7;
        }

        bool require_combine = m_events.size() > 0;

        do
        {
            m_events.emplace_back(s1, s1 + (a - 1) * 24 * 60 * 60 - 1);
            m_events.emplace_back(s1 + b * 24 * 60 * 60, s1 + 7 * 24 * 60 * 60 - 1);

            s1 += 7 * 24 * 60 * 60;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }
};

class Days : public Events
{
private:
    int m_days;

public:
    Days(int n = 1) : m_days(n){};

    bool get_month(time_t start_time, time_t& m_b, time_t& m_e) const
    {
        struct tm t;
#ifdef _MSC_VER
        if (localtime_s(&t, &start_time) != 0)
            return false;
#else
        if (!localtime_r(&start_time, &t))
            return false;
#endif

        t.tm_hour = 0;
        t.tm_min = 0;
        t.tm_sec = 0;
        t.tm_wday = t.tm_yday = 0;
        t.tm_mday = 1;
        t.tm_isdst = -1;

        m_b = mktime(&t);

        t.tm_hour = 0;
        t.tm_min = 0;
        t.tm_sec = 0;
        t.tm_wday = t.tm_yday = 0;
        t.tm_mday = 1;
        t.tm_mon++;
        if (t.tm_mon > 11)
        {
            t.tm_mon %= 12;
            t.tm_year++;
        }
        t.tm_isdst = -1;

        m_e = mktime(&t) - 1;

        return true;
    }

    Events& Less(int a, time_t start_time, time_t end_time)
    {
        if (a == 1)
            return *this;

        bool require_combine = m_events.size() > 0;

        time_t s = start_time, s1, s2;
        do
        {
            if (!get_month(s, s1, s2))
                return *this;

            Event m = Event(s1, s1 + a * m_days * 24 * 60 * 60 - 1).intersect(Event(s1, s2));

            if (!m.is_empty())
                m_events.push_back(m);

            s = s1 = s2 + 1;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& LessEq(int a, time_t start_time, time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        time_t s = start_time, s1, s2;
        do
        {
            if (!get_month(s, s1, s2))
                return *this;

            Event m = Event(s1, s1 + (a + 1) * m_days * 24 * 60 * 60 - 1).intersect(Event(s1, s2));

            if (!m.is_empty())
                m_events.push_back(m);

            s = s1 = s2 + 1;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Greater(int a, time_t start_time, time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        time_t s = start_time, s1, s2;
        do
        {
            if (!get_month(s, s1, s2))
                return *this;

            Event m = Event(s1 + a * m_days * 24 * 60 * 60, s2).intersect(Event(s1, s2));

            if (!m.is_empty())
                m_events.push_back(m);

            s = s1 = s2 + 1;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& GreaterEq(int a, time_t start_time, time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        time_t s = start_time, s1, s2;
        do
        {
            if (!get_month(s, s1, s2))
                return *this;

            Event m = Event(s1 + (a - 1) * m_days * 24 * 60 * 60, s2).intersect(Event(s1, s2));

            if (!m.is_empty())
                m_events.push_back(m);

            s = s1 = s2 + 1;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Equal(int a, time_t start_time, time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        time_t s = start_time, s1, s2;
        do
        {
            if (!get_month(s, s1, s2))
                return *this;

            Event m
                = Event(s1 + (a - 1) * m_days * 24 * 60 * 60 + 1, s1 + a * m_days * 24 * 60 * 60 - 1).intersect(Event(s1, s2));

            if (!m.is_empty())
                m_events.push_back(m);

            s = s1 = s2 + 1;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& NotEqual(int a, time_t start_time, time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        time_t s = start_time, s1, s2;
        do
        {
            if (!get_month(s, s1, s2))
                return *this;

            Event m = Event(s1, s1 + (a - 1) * m_days * 24 * 60 * 60 - 1).intersect(Event(s1, s2));
            if (!m.is_empty())
                m_events.push_back(m);

            m = Event(s1 + (a) *m_days * 24 * 60 * 60 + 1, s2).intersect(Event(s1, s2));
            if (!m.is_empty())
                m_events.push_back(m);

            s = s1 = s2 + 1;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& InRange(int a, int b, time_t start_time, time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        time_t s = start_time, s1, s2;
        do
        {
            if (!get_month(s, s1, s2))
                return *this;

            Event m
                = Event(s1 + (a - 1) * m_days * 24 * 60 * 60 + 1, s1 + b * m_days * 24 * 60 * 60 - 1).intersect(Event(s1, s2));
            if (!m.is_empty())
                m_events.push_back(m);

            s = s1 = s2 + 1;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& OutRange(int a, int b, time_t start_time, time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        time_t s = start_time, s1, s2;
        do
        {
            if (!get_month(s, s1, s2))
                return *this;

            Event m = Event(s1, s1 + (a - 1) * m_days * 24 * 60 * 60 - 1).intersect(Event(s1, s2));
            if (!m.is_empty())
                m_events.push_back(m);

            m = Event(s1 + (b) *m_days * 24 * 60 * 60 + 1, s2).intersect(Event(s1, s2));
            if (!m.is_empty())
                m_events.push_back(m);

            s = s1 = s2 + 1;
        } while (s1 < end_time);

        if (require_combine)
            combine(Events());

        return *this;
    }
};

class Date : public Events
{
private:
    bool get_date(int a_year, unsigned int a_month, unsigned int a_day, time_t& b) const
    {
        if (a_year >= 1970)
        {
            struct tm t;

            t.tm_isdst = -1;
            t.tm_hour = 0;
            t.tm_min = 0;
            t.tm_sec = 0;
            t.tm_wday = t.tm_yday = 0;
            t.tm_mday = static_cast<int>(a_day);
            t.tm_mon = static_cast<int>(a_month) - 1;
            t.tm_year = a_year - 1900;

            b = mktime(&t);
        }
        else
        {
            try
            {
                std::chrono::system_clock::time_point bpt = std::chrono::sys_days{ std::chrono::year_month_day{
                    std::chrono::year{ a_year } / std::chrono::month{ a_month } / std::chrono::day{ a_day } } };

                auto elapsed_sec
                    = std::chrono::duration_cast<std::chrono::seconds>(bpt - std::chrono::system_clock::from_time_t(0));
                b = std::chrono::system_clock::to_time_t(std::chrono::system_clock::time_point(elapsed_sec));
            }
            catch (const std::out_of_range& /*ex*/)
            {
                return false;
            }
        }
        return true;
    }

public:
    Date(){};

    Events& Less(int a_year,
        unsigned int a_month,
        unsigned int a_day,
        [[maybe_unused]] time_t start_time,
        [[maybe_unused]] time_t end_time)
    {
        time_t s1;

        if (!get_date(a_year, a_month, a_day, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(INT64_MIN, s1 - 1);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& LessEq(int a_year,
        unsigned int a_month,
        unsigned int a_day,
        [[maybe_unused]] time_t start_time,
        [[maybe_unused]] time_t end_time)
    {
        time_t s1;

        if (!get_date(a_year, a_month, a_day, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(INT64_MIN, s1 + 24 * 60 * 60 - 1);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Greater(int a_year,
        unsigned int a_month,
        unsigned int a_day,
        [[maybe_unused]] time_t start_time,
        [[maybe_unused]] time_t end_time)
    {
        time_t s1;

        if (!get_date(a_year, a_month, a_day, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(s1 + 24 * 60 * 60, INT64_MAX);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& GreaterEq(int a_year,
        unsigned int a_month,
        unsigned int a_day,
        [[maybe_unused]] time_t start_time,
        [[maybe_unused]] time_t end_time)
    {
        time_t s1;

        if (!get_date(a_year, a_month, a_day, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(s1, INT64_MAX);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Equal(int a_year,
        unsigned int a_month,
        unsigned int a_day,
        [[maybe_unused]] time_t start_time,
        [[maybe_unused]] time_t end_time)
    {
        time_t s1;

        if (!get_date(a_year, a_month, a_day, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(s1, s1 + 24 * 60 * 60 - 1);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& NotEqual(int a_year,
        unsigned int a_month,
        unsigned int a_day,
        [[maybe_unused]] time_t start_time,
        [[maybe_unused]] time_t end_time)
    {
        time_t s1;

        if (!get_date(a_year, a_month, a_day, s1))
            return *this;

        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(INT64_MIN, s1 - 1);
        m_events.emplace_back(s1 + 24 * 60 * 60, INT64_MAX);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& InRange(int a_year,
        unsigned int a_month,
        unsigned int a_day,
        int b_year,
        unsigned int b_month,
        unsigned int b_day,
        [[maybe_unused]] time_t start_time,
        [[maybe_unused]] time_t end_time)
    {
        time_t s1, s2;

        if (!get_date(a_year, a_month, a_day, s1))
            return *this;

        if (!get_date(b_year, b_month, b_day, s2))
            return *this;

        if (s2 < s1)
            return *this;

        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(s1, s2 + 24 * 60 * 60 - 1);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& OutRange(int a_year,
        unsigned int a_month,
        unsigned int a_day,
        int b_year,
        unsigned int b_month,
        unsigned int b_day,
        [[maybe_unused]] time_t start_time,
        [[maybe_unused]] time_t end_time)
    {
        time_t s1, s2;

        if (!get_date(a_year, a_month, a_day, s1))
            return *this;

        if (!get_date(b_year, b_month, b_day, s2))
            return *this;

        if (s2 < s1)
            return *this;

        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(INT64_MIN, s1 - 1);
        m_events.emplace_back(s2 + 24 * 60 * 60, INT64_MAX);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Less(time_t s1, [[maybe_unused]] time_t start_time, [[maybe_unused]] time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(INT64_MIN, s1 - 1);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& LessEq(time_t s1, [[maybe_unused]] time_t start_time, [[maybe_unused]] time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(INT64_MIN, s1 + 24 * 60 * 60 - 1);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Greater(time_t s1, [[maybe_unused]] time_t start_time, [[maybe_unused]] time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(s1 + 24 * 60 * 60, INT64_MAX);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& GreaterEq(time_t s1, [[maybe_unused]] time_t start_time, [[maybe_unused]] time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(s1, INT64_MAX);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& Equal(time_t s1, [[maybe_unused]] time_t start_time, [[maybe_unused]] time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(s1, s1 + 24 * 60 * 60 - 1);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& NotEqual(time_t s1, [[maybe_unused]] time_t start_time, [[maybe_unused]] time_t end_time)
    {
        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(INT64_MIN, s1 - 1);
        m_events.emplace_back(s1 + 24 * 60 * 60, INT64_MAX);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& InRange(time_t s1, time_t s2, [[maybe_unused]] time_t start_time, [[maybe_unused]] time_t end_time)
    {
        if (s2 < s1)
            return *this;

        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(s1, s2 + 24 * 60 * 60 - 1);

        if (require_combine)
            combine(Events());

        return *this;
    }

    Events& OutRange(time_t s1, time_t s2, [[maybe_unused]] time_t start_time, [[maybe_unused]] time_t end_time)
    {
        if (s2 < s1)
            return *this;

        bool require_combine = m_events.size() > 0;

        m_events.emplace_back(INT64_MIN, s1 - 1);
        m_events.emplace_back(s2 + 24 * 60 * 60, INT64_MAX);

        if (require_combine)
            combine(Events());

        return *this;
    }
};

}
}
#endif