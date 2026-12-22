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

#include <sstream>
#include <somi/config.h>
#include <somi/dataobj.h>
#include <somi/error.h>
#include <somi/conditions/error.h>
#include <somi/hl7/message.h>

#include <dcmtk/dcmdata/dcpath.h>
#include <dcmtk/ofstd/ofdate.h>
#include <dcmtk/ofstd/oftime.h>

#include <somi/utils/utils.h>
#include <somi/utils/strutil.h>

#include <somi/scripting/factory.h>
#include <somi/scripting/context.h>

// prevent error with wingdi constants
#ifdef _MSC_VER
#ifdef ERROR
#undef ERROR
#endif
#endif

#include "conditionParser.h"
#include "conditionLexer.h"
#include "conditionParserBaseListener.h"
#include "antlr4-runtime/tree/IterativeParseTreeWalker.h"

#include "future.h"
#include "error.h"
#include <stdint.h>

#include <somi/conditions/interpreter.h>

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

namespace condition
{

static std::string trim_quotes(std::string str)
{
    if (str.length() > 1)
    {
        str = str.substr(1, str.length() - 2);
    }
    return str;
}

enum class DataType
{
    null,
    string,
    integer,
    number,
    event
};

class Data
{
public:
    virtual std::unique_ptr<Data> clone() const = 0;

    virtual DataType typeOf() const
    {
        return DataType::null;
    }
    virtual bool asEvents(somi::condition::Events& r, const Context& ctx) const = 0;
    virtual bool asString(std::string& r, const Context& ctx) const = 0;
    virtual bool asInteger(int64_t& r, const Context& ctx) const = 0;
    virtual bool asNumber(double& r, const Context& ctx) const = 0;

    // seconds since 00:00:00
    virtual bool asTimeOfDay(unsigned int& t, const Context& ctx) const = 0;
    // 1..7
    virtual bool asDayOfWeek(unsigned int& t, const Context& ctx) const = 0;
    // 1..31
    virtual bool asDayOfMonth(unsigned int& t, const Context& ctx) const = 0;
    // 1..4
    virtual bool asWeekOfMonth(unsigned int& t, const Context& ctx) const = 0;
    // 1..12
    virtual bool asMonthOfYear(unsigned int& t, const Context& ctx) const = 0;
    // UTC timestamp
    virtual bool asDate(time_t& t, const Context& ctx) const = 0;

    virtual ~Data()
    {
    }

    virtual OFCondition lt(const Data& d, const Context& ctx, somi::condition::Events& e) const
    {
        return EC_IllegalCall;
    }
    virtual OFCondition le(const Data& d, const Context& ctx, somi::condition::Events& e) const
    {
        return EC_IllegalCall;
    }
    virtual OFCondition gt(const Data& d, const Context& ctx, somi::condition::Events& e) const
    {
        return EC_IllegalCall;
    }
    virtual OFCondition ge(const Data& d, const Context& ctx, somi::condition::Events& e) const
    {
        return EC_IllegalCall;
    }
    virtual OFCondition eq(const Data& d, const Context& ctx, somi::condition::Events& e) const
    {
        return EC_IllegalCall;
    }
    virtual OFCondition ne(const Data& d, const Context& ctx, somi::condition::Events& e) const
    {
        return EC_IllegalCall;
    }
    virtual OFCondition inrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const
    {
        return EC_IllegalCall;
    }
    virtual OFCondition outrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const
    {
        return EC_IllegalCall;
    }

protected:
private:
};

class DataEvent : public Data
{
public:
    DataEvent(somi::condition::Events v) : m_value(v)
    {
    }

    DataEvent(const DataEvent& that) : m_value(that.m_value)
    {
    }
    std::unique_ptr<Data> clone() const override
    {
        return std::make_unique<DataEvent>(*this);
    }

    DataType typeOf() const override
    {
        return DataType::event;
    }

    bool asEvents(somi::condition::Events& r, const Context& ctx) const override
    {
        r = m_value;
        return true;
    }
    bool asString(std::string& r, const Context& ctx) const override
    {
        if (m_value.is_infinite())
        {
            r = "true";
        }
        else if (m_value.is_empty())
        {
            r = "false";
        }
        else
        {
            r = "may be true";
        }
        return true;
    }
    bool asInteger(int64_t& r, const Context& ctx) const override
    {
        return false;
    }
    bool asNumber(double& r, const Context& ctx) const override
    {
        return false;
    }
    bool asDate(time_t& t, const Context& ctx) const override
    {
        return false;
    }
    bool asTimeOfDay(unsigned int& t, const Context& ctx) const override
    {
        return false;
    }
    bool asWeekOfMonth(unsigned int& t, const Context& ctx) const override
    {
        return false;
    }
    bool asDayOfWeek(unsigned int& t, const Context& ctx) const override
    {
        return false;
    }
    bool asDayOfMonth(unsigned int& t, const Context& ctx) const override
    {
        return false;
    }
    bool asMonthOfYear(unsigned int& t, const Context& ctx) const override
    {
        return false;
    }

private:
    somi::condition::Events m_value;
};

template<typename T>
class DataNumber : public Data
{
public:
    DataNumber(const T& v) : m_value(v)
    {
    }

    DataNumber(const DataNumber& that) : m_value(that.m_value)
    {
    }

    std::unique_ptr<Data> clone() const override
    {
        return std::make_unique<DataNumber<T>>(*this);
    }

    DataType typeOf() const override
    {
        return DataType::number;
    }

    bool asEvents(somi::condition::Events& r, const Context& ctx) const override
    {
        return false;
    }

    bool asString(std::string& r, const Context& ctx) const override
    {
        r = std::to_string(m_value);
        return true;
    }

    bool asInteger(int64_t& r, const Context& ctx) const override
    {
        r = static_cast<int64_t>(m_value);
        return true;
    }

    bool asNumber(double& r, const Context& ctx) const override
    {
        r = m_value;
        return true;
    }

    bool asDate(time_t& t, const Context& ctx) const override
    {
        return false;
    }

    bool asTimeOfDay(unsigned int& t, const Context& ctx) const override
    {
        unsigned int r = static_cast<unsigned int>(m_value);
        if (r == 0 || r >= 24 * 60 * 60)
            return false;
        t = r;
        return true;
    }

    bool asWeekOfMonth(unsigned int& t, const Context& ctx) const override
    {
        unsigned int r = static_cast<unsigned int>(m_value);
        if (r < 1 || r > 5)
            return false;
        t = r;
        return true;
    }

    bool asDayOfMonth(unsigned int& t, const Context& ctx) const override
    {
        unsigned int r = static_cast<unsigned int>(m_value);
        if (r < 1 || r > 31)
            return false;
        t = r;
        return true;
    }

    bool asDayOfWeek(unsigned int& t, const Context& ctx) const override
    {
        unsigned int r = static_cast<unsigned int>(m_value);
        if (r < 1 || r > 7)
            return false;
        t = r;
        return true;
    }

    bool asMonthOfYear(unsigned int& t, const Context& ctx) const override
    {
        unsigned int r = static_cast<unsigned int>(m_value);
        if (r < 1 || r > 31)
            return false;
        t = r;
        return true;
    }

    OFCondition lt(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        double val2;
        if (!d.asNumber(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(m_value < val2);

        return EC_Normal;
    }

    OFCondition le(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        double val2;
        if (!d.asNumber(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(m_value <= val2);

        return EC_Normal;
    }

    OFCondition gt(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        double val2;
        if (!d.asNumber(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(m_value > val2);

        return EC_Normal;
    }

    OFCondition ge(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        double val2;
        if (!d.asNumber(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(m_value >= val2);

        return EC_Normal;
    }

    OFCondition eq(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        double val2;
        if (!d.asNumber(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(m_value >= val2);

        return EC_Normal;
    }

    OFCondition ne(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        double val2;
        if (!d.asNumber(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(m_value != val2);

        return EC_Normal;
    }

    OFCondition inrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const override
    {
        double val2, val3;
        if (!d1.asNumber(val2, ctx))
            return EC_IllegalParameter;
        if (!d2.asNumber(val3, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val2 <= val3 && m_value >= val2 && m_value <= val3);

        return EC_Normal;
    }

    OFCondition outrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const override
    {
        double val2, val3;
        if (!d1.asNumber(val2, ctx))
            return EC_IllegalParameter;
        if (!d2.asNumber(val3, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val2 < val3 && (m_value < val2 || m_value > val3));

        return EC_Normal;
    }

private:
    T m_value;
};

template<typename T>
class DataStringBase : public Data
{
public:
    virtual T valueOf(const Context& ctx) const = 0;

    DataType typeOf() const override
    {
        return DataType::string;
    }

    bool asEvents(somi::condition::Events& r, const Context& ctx) const override
    {
        if (valueOf(ctx) == "true")
        {
            r = somi::condition::Events(true);
            return true;
        }
        if (valueOf(ctx) == "false")
        {
            r = somi::condition::Events(false);
            return true;
        }
        return false;
    }

    bool asString(std::string& r, const Context& ctx) const override
    {
        r = valueOf(ctx);
        return true;
    }

    bool asNumber(double& r, const Context& ctx) const override
    {
        try
        {
            r = std::stod(valueOf(ctx));
        }
        catch (...)
        {
            return false;
        }
        return true;
    }

    bool asInteger(int64_t& r, const Context& ctx) const override
    {
        try
        {
            r = std::stoll(valueOf(ctx));
        }
        catch (...)
        {
            return false;
        }
        return true;
    }

    bool asDate(time_t& t, const Context& ctx) const override
    {
        if (!date8601_to_epoch(t, valueOf(ctx)))
            return false;
        return true;
    }

    bool asTimeOfDay(unsigned int& t, const Context& ctx) const override
    {
        OFTime time1;

        if (!time1.setISOFormattedTime(valueOf(ctx)))
            return false;

        t = static_cast<unsigned int>(time1.getTimeInSeconds());
        return true;
    }

    bool asWeekOfMonth(unsigned int& t, const Context& ctx) const override
    {
        int64_t value;
        if (!asInteger(value, ctx))
            return false;
        if (value < 1 || value > 5)
            return false;
        t = static_cast<unsigned int>(value);
        return true;
    }

    bool asDayOfMonth(unsigned int& t, const Context& ctx) const override
    {
        int64_t value;
        if (!asInteger(value, ctx))
            return false;
        if (value < 1 || value > 32)
            return false;
        t = static_cast<unsigned int>(value);
        return true;
    }

    bool asDayOfWeek(unsigned int& t, const Context& ctx) const override
    {
        if (valueOf(ctx).length() >= 3)
        {
            if (valueOf(ctx) == "mon")
            {
                t = 1;
            }
            else if (valueOf(ctx) == "tue")
            {
                t = 2;
            }
            else if (valueOf(ctx) == "wed")
            {
                t = 3;
            }
            else if (valueOf(ctx) == "thu")
            {
                t = 4;
            }
            else if (valueOf(ctx) == "fri")
            {
                t = 5;
            }
            else if (valueOf(ctx) == "sat")
            {
                t = 6;
            }
            else if (valueOf(ctx) == "sun")
            {
                t = 7;
            }
            else
                return false;
        }
        else
        {
            int64_t value;
            if (!asInteger(value, ctx))
                return false;
            if (value < 1 || value > 7)
                return false;
            t = static_cast<unsigned int>(value);
        }
        return true;
    }

    bool asMonthOfYear(unsigned int& t, const Context& ctx) const override
    {
        int64_t value;
        if (!asInteger(value, ctx))
            return false;
        if (value < 1 || value > 31)
            return false;
        t = static_cast<unsigned int>(value);
        return true;
    }

    OFCondition lt(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val2;
        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(valueOf(ctx) < val2);

        return EC_Normal;
    }

    OFCondition le(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val2;
        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(valueOf(ctx) <= val2);

        return EC_Normal;
    }

    OFCondition gt(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val2;
        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(valueOf(ctx) > val2);

        return EC_Normal;
    }

    OFCondition ge(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val2;
        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(valueOf(ctx) >= val2);

        return EC_Normal;
    }

    OFCondition eq(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val2;
        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(valueOf(ctx) == val2);

        return EC_Normal;
    }

    OFCondition ne(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val2;
        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(valueOf(ctx) != val2);

        return EC_Normal;
    }

    OFCondition inrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val2, val3;
        if (!d1.asString(val2, ctx))
            return EC_IllegalParameter;
        if (!d2.asString(val3, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val2 <= val3 && valueOf(ctx) >= val2 && valueOf(ctx) <= val3);

        return EC_Normal;
    }

    OFCondition outrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val2, val3;
        if (!d1.asString(val2, ctx))
            return EC_IllegalParameter;
        if (!d2.asString(val3, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val2 < val3 && (valueOf(ctx) < val2 || valueOf(ctx) > val3));

        return EC_Normal;
    }
};

class DataString : public DataStringBase<const std::string&>
{
public:
    DataString(std::string v) : m_value(v)
    {
    }

    DataString(const DataString& that) = default;

    DataString(DataString&& that) = default;

    std::unique_ptr<Data> clone() const override
    {
        return std::make_unique<DataString>(*this);
    }

    const std::string& valueOf(const Context& ctx) const override
    {
        return m_value;
    }

private:
    std::string m_value;
};

class DataFunction : public Data
{
public:
    DataFunction(size_t token) : m_token(token)
    {
    }

    DataFunction(const DataFunction& that) : m_token(that.m_token)
    {
    }
    std::unique_ptr<Data> clone() const override
    {
        return std::make_unique<DataFunction>(*this);
    }

    DataType typeOf() const override
    {
        return DataType::event;
    }

    bool asEvents(somi::condition::Events& r, const Context& ctx) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            case conditionLexer::DAYOFWEEK:
            case conditionLexer::WEEKOFMONTH:
            case conditionLexer::DAYOFMONTH:
            case conditionLexer::DATE:
            default:
                return false;
        }
        return false;
    }
    bool asString(std::string& r, const Context& ctx) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            {
                char mbstr[100];
                time_t t;
                struct tm tmp;
                t = time(nullptr);
#ifdef _MSC_VER
                if (localtime_s(&tmp, &t) != 0)
                    return false;
#else
                if (!localtime_r(&t, &tmp))
                    return false;
#endif

                size_t size = std::strftime(mbstr, sizeof(mbstr), "%H:%M:%S", &tmp);
                if (size == 0)
                    return false;
                r.assign(mbstr, size);
            }
            break;
            case conditionLexer::DAYOFWEEK:
            {
                time_t t;
                struct tm tmp;
                t = time(nullptr);
#ifdef _MSC_VER
                if (localtime_s(&tmp, &t) != 0)
                    return false;
#else
                if (!localtime_r(&t, &tmp))
                    return false;
#endif

                int cur_wday = ((tmp.tm_wday + 6) % 7) + 1;
                switch (cur_wday)
                {
                    case 1:
                        r = "mon";
                        break;
                    case 2:
                        r = "tue";
                        break;
                    case 3:
                        r = "wed";
                        break;
                    case 4:
                        r = "thu";
                        break;
                    case 5:
                        r = "fri";
                        break;
                    case 6:
                        r = "sat";
                        break;
                    case 7:
                        r = "sun";
                        break;
                    default:
                        return false;
                }
            }
            break;
            case conditionLexer::WEEKOFMONTH:
            {
                time_t t;
                struct tm tmp;
                t = time(nullptr);
#ifdef _MSC_VER
                if (localtime_s(&tmp, &t) != 0)
                    return false;
#else
                if (!localtime_r(&t, &tmp))
                    return false;
#endif
                r = std::to_string(((tmp.tm_mday - 1) / 7) + 1);
            }
            break;
            case conditionLexer::DAYOFMONTH:
            {
                time_t t;
                struct tm tmp;
                t = time(nullptr);
#ifdef _MSC_VER
                if (localtime_s(&tmp, &t) != 0)
                    return false;
#else
                if (!localtime_r(&t, &tmp))
                    return false;
#endif
                r = std::to_string(tmp.tm_mday);
            }
            break;
            case conditionLexer::DATE:
            {
                char mbstr[100];
                time_t t;
                struct tm tmp;
                t = time(nullptr);
#ifdef _MSC_VER
                if (localtime_s(&tmp, &t) != 0)
                    return false;
#else
                if (!localtime_r(&t, &tmp))
                    return false;
#endif
                size_t size = std::strftime(mbstr, sizeof(mbstr), "%FT%T", &tmp);
                if (size == 0)
                    return false;
                r = mbstr;
            }
            break;
            default:
                return false;
        }
        return true;
    }
    bool asInteger(int64_t& r, const Context& ctx) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            {
                time_t t;
                struct tm tmp;
                t = time(nullptr);
#ifdef _MSC_VER
                if (localtime_s(&tmp, &t) != 0)
                    return false;
#else
                if (!localtime_r(&t, &tmp))
                    return false;
#endif

                r = static_cast<int64_t>(tmp.tm_hour) * 60 * 60 + tmp.tm_min * 60 + tmp.tm_sec;
            }
            break;
            case conditionLexer::DAYOFWEEK:
            {
                time_t t;
                struct tm tmp;
                t = time(nullptr);
#ifdef _MSC_VER
                if (localtime_s(&tmp, &t) != 0)
                    return false;
#else
                if (!localtime_r(&t, &tmp))
                    return false;
#endif

                r = ((static_cast<int64_t>(tmp.tm_wday) + 6) % 7) + 1;
            }
            break;
            case conditionLexer::WEEKOFMONTH:
            {
                time_t t;
                struct tm tmp;
                t = time(nullptr);
#ifdef _MSC_VER
                if (localtime_s(&tmp, &t) != 0)
                    return false;
#else
                if (!localtime_r(&t, &tmp))
                    return false;
#endif
                r = ((tmp.tm_mday - 1) / 7) + 1;
            }
            break;
            case conditionLexer::DAYOFMONTH:
            {
                time_t t;
                struct tm tmp;
                t = time(nullptr);
#ifdef _MSC_VER
                if (localtime_s(&tmp, &t) != 0)
                    return false;
#else
                if (!localtime_r(&t, &tmp))
                    return false;
#endif
                r = tmp.tm_mday;
            }
            break;
            case conditionLexer::DATE:
            {
                time_t t;
                t = time(nullptr);

                r = t;
            }
            break;
            default:
                return false;
        }
        return true;
    }
    bool asNumber(double& r, const Context& ctx) const override
    {
        int64_t r2;
        if (!asInteger(r2, ctx))
            return false;
        r = static_cast<double>(r2);
        return true;
    }
    bool asDate(time_t& t, const Context& ctx) const override
    {
        if (m_token == conditionLexer::DATE)
        {
            int64_t r;
            if (!asInteger(r, ctx))
                return false;
            t = r;
            return true;
        }
        return false;
    }
    bool asTimeOfDay(unsigned int& t, const Context& ctx) const override
    {
        if (m_token == conditionLexer::TIMEOFDAY)
        {
            int64_t r;
            if (!asInteger(r, ctx))
                return false;
            t = static_cast<unsigned int>(r);
            return true;
        }
        return false;
    }
    bool asWeekOfMonth(unsigned int& t, const Context& ctx) const override
    {
        if (m_token == conditionLexer::WEEKOFMONTH)
        {
            int64_t r;
            if (!asInteger(r, ctx))
                return false;
            t = static_cast<unsigned int>(r);
            return true;
        }
        return false;
    }
    bool asDayOfWeek(unsigned int& t, const Context& ctx) const override
    {
        if (m_token == conditionLexer::DAYOFWEEK)
        {
            int64_t r;
            if (!asInteger(r, ctx))
                return false;
            t = static_cast<unsigned int>(r);
            return true;
        }
        return false;
    }
    bool asDayOfMonth(unsigned int& t, const Context& ctx) const override
    {
        if (m_token == conditionLexer::DAYOFMONTH)
        {
            int64_t r;
            if (!asInteger(r, ctx))
                return false;
            t = static_cast<unsigned int>(r);
            return true;
        }
        return false;
    }
    bool asMonthOfYear(unsigned int& t, const Context& ctx) const override
    {
        return false;
    }

    OFCondition lt(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            {
                unsigned int value;
                if (!d.asTimeOfDay(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Hours().Less(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFWEEK:
            {
                unsigned int value;
                if (!d.asDayOfWeek(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::WDays().Less(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::WEEKOFMONTH:
            {
                unsigned int value;
                if (!d.asWeekOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(7).Less(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFMONTH:
            {
                unsigned int value;
                if (!d.asDayOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(1).Less(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DATE:
            {
                time_t value;
                if (!d.asDate(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Date().Less(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition le(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            {
                unsigned int value;
                if (!d.asTimeOfDay(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Hours().LessEq(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFWEEK:
            {
                unsigned int value;
                if (!d.asDayOfWeek(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::WDays().LessEq(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::WEEKOFMONTH:
            {
                unsigned int value;
                if (!d.asWeekOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(7).LessEq(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFMONTH:
            {
                unsigned int value;
                if (!d.asDayOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(1).LessEq(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DATE:
            {
                time_t value;
                if (!d.asDate(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Date().LessEq(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition gt(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            {
                unsigned int value;
                if (!d.asTimeOfDay(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Hours().Greater(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFWEEK:
            {
                unsigned int value;
                if (!d.asDayOfWeek(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::WDays().Greater(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::WEEKOFMONTH:
            {
                unsigned int value;
                if (!d.asWeekOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(7).Greater(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFMONTH:
            {
                unsigned int value;
                if (!d.asDayOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(1).Greater(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DATE:
            {
                time_t value;
                if (!d.asDate(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Date().Greater(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition ge(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            {
                unsigned int value;
                if (!d.asTimeOfDay(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Hours().GreaterEq(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFWEEK:
            {
                unsigned int value;
                if (!d.asDayOfWeek(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::WDays().GreaterEq(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::WEEKOFMONTH:
            {
                unsigned int value;
                if (!d.asWeekOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(7).GreaterEq(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFMONTH:
            {
                unsigned int value;
                if (!d.asDayOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(1).GreaterEq(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DATE:
            {
                time_t value;
                if (!d.asDate(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Date().GreaterEq(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition eq(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            {
                unsigned int value;
                if (!d.asTimeOfDay(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Hours().Equal(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFWEEK:
            {
                unsigned int value;
                if (!d.asDayOfWeek(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::WDays().Equal(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::WEEKOFMONTH:
            {
                unsigned int value;
                if (!d.asWeekOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(7).Equal(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFMONTH:
            {
                unsigned int value;
                if (!d.asDayOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(1).Equal(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DATE:
            {
                time_t value;
                if (!d.asDate(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Date().Equal(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition ne(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            {
                unsigned int value;
                if (!d.asTimeOfDay(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Hours().NotEqual(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFWEEK:
            {
                unsigned int value;
                if (!d.asDayOfWeek(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::WDays().NotEqual(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::WEEKOFMONTH:
            {
                unsigned int value;
                if (!d.asWeekOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(7).NotEqual(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFMONTH:
            {
                unsigned int value;
                if (!d.asDayOfMonth(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(1).NotEqual(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DATE:
            {
                time_t value;
                if (!d.asDate(value, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Date().NotEqual(value, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition inrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            {
                unsigned int a, b;
                if (!d1.asTimeOfDay(a, ctx))
                    return EC_IllegalParameter;
                if (!d2.asTimeOfDay(b, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Hours().InRange(a, b, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFWEEK:
            {
                unsigned int a, b;
                if (!d1.asDayOfWeek(a, ctx))
                    return EC_IllegalParameter;
                if (!d2.asDayOfWeek(b, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::WDays().InRange(a, b, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::WEEKOFMONTH:
            {
                unsigned int a, b;
                if (!d1.asWeekOfMonth(a, ctx))
                    return EC_IllegalParameter;
                if (!d2.asWeekOfMonth(b, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(7).InRange(a, b, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFMONTH:
            {
                unsigned int a, b;
                if (!d1.asDayOfMonth(a, ctx))
                    return EC_IllegalParameter;
                if (!d2.asDayOfMonth(b, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(1).InRange(a, b, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DATE:
            {
                time_t a, b;
                if (!d1.asDate(a, ctx))
                    return EC_IllegalParameter;
                if (!d2.asDate(b, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Date().InRange(a, b, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition outrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const override
    {
        switch (m_token)
        {
            case conditionLexer::TIMEOFDAY:
            {
                unsigned int a, b;
                if (!d1.asTimeOfDay(a, ctx))
                    return EC_IllegalParameter;
                if (!d2.asTimeOfDay(b, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Hours().OutRange(a, b, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFWEEK:
            {
                unsigned int a, b;
                if (!d1.asDayOfWeek(a, ctx))
                    return EC_IllegalParameter;
                if (!d2.asDayOfWeek(b, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::WDays().OutRange(a, b, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::WEEKOFMONTH:
            {
                unsigned int a, b;
                if (!d1.asWeekOfMonth(a, ctx))
                    return EC_IllegalParameter;
                if (!d2.asWeekOfMonth(b, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(7).OutRange(a, b, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DAYOFMONTH:
            {
                unsigned int a, b;
                if (!d1.asDayOfMonth(a, ctx))
                    return EC_IllegalParameter;
                if (!d2.asDayOfMonth(b, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Days(1).OutRange(a, b, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
            case conditionLexer::DATE:
            {
                time_t a, b;
                if (!d1.asDate(a, ctx))
                    return EC_IllegalParameter;
                if (!d2.asDate(b, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Date().OutRange(a, b, ctx.event_time(), ctx.event_horizon());
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }

private:
    size_t m_token;
};

class DataContextDoc : public DataStringBase<std::string>
{
public:
    DataContextDoc(const std::string& name) : m_docname(name)
    {
    }

    DataContextDoc(const DataContextDoc& that) = default;

    DataContextDoc(DataContextDoc&& that) = default;

    std::unique_ptr<Data> clone() const override
    {
        return std::make_unique<DataContextDoc>(*this);
    }

    std::string valueOf(const Context& ctx) const override
    {
        std::string s;
        ctx.cdata().getAsString(m_docname, 0, s);
        return s;
    }

private:
    std::string m_docname;
};

class DataDicomAddr : public Data
{
public:
    DataDicomAddr(std::string path) : m_path(path)
    {
        if (m_path_int.parse(m_path, false).bad())
            throw std::invalid_argument("Invalid dicom path " + m_path);

        auto n = m_path_int.nodes().back();
        DcmTag tag(n.getGroup(), n.getElement());
        tag.lookupVRinDictionary();
        m_evr = tag.getEVR();
    }

    DataDicomAddr(const DataDicomAddr& that) : m_evr(that.m_evr), m_path(that.m_path), m_path_int(that.m_path_int)
    {
    }
    std::unique_ptr<Data> clone() const override
    {
        return std::make_unique<DataDicomAddr>(*this);
    }

    DataType typeOf() const override
    {
        return DataType::string;
    }

    bool asEvents(somi::condition::Events& r, const Context& ctx) const override
    {
        if (!ctx.dset())
            return false;

        const somi::data::object* mo = ctx.dset();
        somi::data::object::get_result_type res;

        somi::data::object::match_result found = mo->getElement(m_path, res);

        r = somi::condition::Events(found != somi::data::object::morNotFound);

        if (found == somi::data::object::morNotFound)
            return false;
        return true;
    }
    bool asString(std::string& r, const Context& ctx) const override
    {
        if (!ctx.dset())
            return false;

        const somi::data::object* mo = ctx.dset();
        somi::data::object::get_result_type res;

        somi::data::object::match_result found = mo->getElement(m_path, res, true);

        if (found == somi::data::object::morNotFound || !std::holds_alternative<std::string>(res))
            return false;
        r = std::get<std::string>(res);
        return true;
    }
    bool asNumber(double& r, const Context& ctx) const override
    {
        if (!ctx.dset())
            return false;

        const somi::data::object* mo = ctx.dset();
        somi::data::object::get_result_type res;
        somi::data::object::match_result found = mo->getElement(m_path, res);

        if (found == somi::data::object::morEmpty || found == somi::data::object::morNotFound)
            return false;

        try
        {
            std::visit(
                [&r](auto&& arg)
                {
                    using T = std::decay_t<decltype(arg)>;
                    if constexpr (std::is_same_v<T, int64_t>)
                    {
                        r = (double) arg;
                    }
                    else if constexpr (std::is_same_v<T, uint64_t>)
                    {
                        r = (double) arg;
                    }
                    else if constexpr (std::is_same_v<T, double>)
                    {
                        r = arg;
                    }
                    else if constexpr (std::is_same_v<T, std::string>)
                    {
                        r = std::stod(arg);
                    }
                    else
                        throw std::logic_error("empty value");
                },
                res);
        }
        catch (...)
        {
            return false;
        }

        return true;
    }
    bool asInteger(int64_t& r, const Context& ctx) const override
    {
        if (!ctx.dset())
            return false;

        const somi::data::object* mo = ctx.dset();
        somi::data::object::get_result_type res;
        somi::data::object::match_result found = mo->getElement(m_path, res);

        if (found == somi::data::object::morEmpty || found == somi::data::object::morNotFound)
            return false;

        try
        {
            std::visit(
                [&r](auto&& arg)
                {
                    using T = std::decay_t<decltype(arg)>;
                    if constexpr (std::is_same_v<T, int64_t>)
                    {
                        r = arg;
                    }
                    else if constexpr (std::is_same_v<T, uint64_t>)
                    {
                        r = static_cast<int64_t>(arg);
                    }
                    else if constexpr (std::is_same_v<T, double>)
                    {
                        r = static_cast<int64_t>(arg);
                    }
                    else if constexpr (std::is_same_v<T, std::string>)
                    {
                        long long int r2 = std::stoll(arg);
                        r = r2;
                    }
                    else
                        throw std::logic_error("empty value");
                },
                res);
        }
        catch (...)
        {
            return false;
        }
        return true;
    }
    bool asDate(time_t& t, const Context& ctx) const override
    {
        if (!ctx.dset())
            return false;

        const somi::data::object* mo = ctx.dset();
        somi::data::object::get_result_type res;
        DcmEVR evr;

        if (mo->getElement(m_path, res, true, &evr) != somi::data::object::morFound)
            return false;

        auto* strRes = std::get_if<std::string>(&res);
        if (strRes && (evr == EVR_DT || evr == EVR_DA))
        {
            return date8601_to_epoch(t, *strRes);
        }
        return false;
    }
    bool asTimeOfDay(unsigned int& t, const Context& ctx) const override
    {
        if (!ctx.dset())
            return false;

        const somi::data::object* mo = ctx.dset();
        somi::data::object::get_result_type res;
        DcmEVR evr;

        if (mo->getElement(m_path, res, true, &evr) != somi::data::object::morFound)
            return false;

        auto* strRes = std::get_if<std::string>(&res);
        if (strRes)
        {
            if (evr == EVR_TM)
            {
                OFTime field_time;
                if (!field_time.setISOFormattedTime(*strRes))
                {
                    return false;
                }
                t = static_cast<unsigned int>(field_time.getTimeInSeconds());
                return true;
            }
            else if (evr == EVR_DT)
            {
                time_t t1;
                if (!date8601_to_epoch(t1, *strRes))
                    return false;
                struct tm tms;
#ifdef _MSC_VER
                localtime_s(&tms, &t1);
#else
                localtime_r(&t1, &tms);
#endif
                t = tms.tm_hour * 60 * 60 + tms.tm_min * 60 + tms.tm_sec;
                return true;
            }
        }
        return false;
    }
    bool asWeekOfMonth(unsigned int& t, const Context& ctx) const override
    {
        if (!ctx.dset())
            return false;

        const somi::data::object* mo = ctx.dset();
        somi::data::object::get_result_type res;
        DcmEVR evr;

        if (mo->getElement(m_path, res, true, &evr) != somi::data::object::morFound)
            return false;

        auto* strRes = std::get_if<std::string>(&res);

        if (strRes)
        {
            if (evr == EVR_DT || evr == EVR_DA)
            {
                time_t t1;
                if (!date8601_to_epoch(t1, *strRes))
                    return false;
                struct tm tms;
#ifdef _MSC_VER
                localtime_s(&tms, &t1);
#else
                localtime_r(&t1, &tms);
#endif
                t = static_cast<unsigned int>(std::ceil(tms.tm_mday / 7));
                return true;
            }
        }
        return false;
    }
    bool asDayOfWeek(unsigned int& t, const Context& ctx) const override
    {
        if (!ctx.dset())
            return false;

        const somi::data::object* mo = ctx.dset();
        somi::data::object::get_result_type res;
        DcmEVR evr;

        if (mo->getElement(m_path, res, true, &evr) != somi::data::object::morFound)
            return false;

        auto* strRes = std::get_if<std::string>(&res);

        if (strRes)
        {
            if (evr == EVR_DT || evr == EVR_DA)
            {
                time_t t1;
                if (!date8601_to_epoch(t1, *strRes))
                    return false;
                struct tm tms;
#ifdef _MSC_VER
                localtime_s(&tms, &t1);
#else
                localtime_r(&t1, &tms);
#endif
                t = ((tms.tm_wday + 6) % 7) + 1;
                return true;
            }
        }
        return false;
    }
    bool asDayOfMonth(unsigned int& t, const Context& ctx) const override
    {
        if (!ctx.dset())
            return false;

        const somi::data::object* mo = ctx.dset();
        somi::data::object::get_result_type res;
        DcmEVR evr;

        if (mo->getElement(m_path, res, true, &evr) != somi::data::object::morFound)
            return false;

        auto* strRes = std::get_if<std::string>(&res);

        if (strRes)
        {
            if (evr == EVR_DT || evr == EVR_DA)
            {
                time_t t1;
                if (!date8601_to_epoch(t1, *strRes))
                    return false;
                struct tm tms;
#ifdef _MSC_VER
                localtime_s(&tms, &t1);
#else
                localtime_r(&t1, &tms);
#endif
                t = tms.tm_mday;
                return true;
            }
        }
        return false;
    }
    bool asMonthOfYear(unsigned int& t, const Context& ctx) const override
    {
        if (!ctx.dset())
            return false;

        const somi::data::object* mo = ctx.dset();
        somi::data::object::get_result_type res;
        DcmEVR evr;

        if (mo->getElement(m_path, res, true, &evr) != somi::data::object::morFound)
            return false;

        auto* strRes = std::get_if<std::string>(&res);

        if (strRes)
        {
            if (evr == EVR_DT || evr == EVR_DA)
            {
                time_t t1;
                if (!date8601_to_epoch(t1, *strRes))
                    return false;
                struct tm tms;
#ifdef _MSC_VER
                localtime_s(&tms, &t1);
#else
                localtime_r(&t1, &tms);
#endif
                t = tms.tm_mon + 1;
                return true;
            }
        }
        return false;
    }

    OFCondition lt(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        _check_evr(ctx);

        switch (m_evr)
        {
            case EVR_TM:
            {
                unsigned int value1, value2;
                if (!asTimeOfDay(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asTimeOfDay(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 < value2);
                return EC_Normal;
            }
            case EVR_DT:
            case EVR_DA:
            {
                time_t value1, value2;
                if (!asDate(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asDate(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 < value2);
                return EC_Normal;
            }
            case EVR_AS:
            {
                std::string str1, str2;
                uint64_t value1, value2;
                if (!asString(str1, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value1, str1))
                    return EC_IllegalParameter;
                if (!d.asString(str2, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value2, str2))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 < value2);
                return EC_Normal;
            }
            default:
            {
                std::string value1, value2;
                if (!asString(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asString(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 < value2);
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition le(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        _check_evr(ctx);

        switch (m_evr)
        {
            case EVR_TM:
            {
                unsigned int value1, value2;
                if (!asTimeOfDay(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asTimeOfDay(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 <= value2);
                return EC_Normal;
            }
            case EVR_DT:
            case EVR_DA:
            {
                time_t value1, value2;
                if (!asDate(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asDate(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 <= value2);
                return EC_Normal;
            }
            case EVR_AS:
            {
                std::string str1, str2;
                uint64_t value1, value2;
                if (!asString(str1, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value1, str1))
                    return EC_IllegalParameter;
                if (!d.asString(str2, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value2, str2))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 <= value2);
                return EC_Normal;
            }
            default:
            {
                std::string value1, value2;
                if (!asString(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asString(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 <= value2);
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition gt(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        _check_evr(ctx);

        switch (m_evr)
        {
            case EVR_TM:
            {
                unsigned int value1, value2;
                if (!asTimeOfDay(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asTimeOfDay(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 > value2);
                return EC_Normal;
            }
            case EVR_DT:
            case EVR_DA:
            {
                time_t value1, value2;
                if (!asDate(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asDate(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 > value2);
                return EC_Normal;
            }
            case EVR_AS:
            {
                std::string str1, str2;
                uint64_t value1, value2;
                if (!asString(str1, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value1, str1))
                    return EC_IllegalParameter;
                if (!d.asString(str2, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value2, str2))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 > value2);
                return EC_Normal;
            }
            default:
            {
                std::string value1, value2;
                if (!asString(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asString(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 > value2);
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition ge(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        _check_evr(ctx);

        switch (m_evr)
        {
            case EVR_TM:
            {
                unsigned int value1, value2;
                if (!asTimeOfDay(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asTimeOfDay(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 >= value2);
                return EC_Normal;
            }
            case EVR_DT:
            case EVR_DA:
            {
                time_t value1, value2;
                if (!asDate(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asDate(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 >= value2);
                return EC_Normal;
            }
            case EVR_AS:
            {
                std::string str1, str2;
                uint64_t value1, value2;
                if (!asString(str1, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value1, str1))
                    return EC_IllegalParameter;
                if (!d.asString(str2, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value2, str2))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 >= value2);
                return EC_Normal;
            }
            default:
            {
                std::string value1, value2;
                if (!asString(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asString(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 >= value2);
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition eq(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        _check_evr(ctx);

        switch (m_evr)
        {
            case EVR_TM:
            {
                unsigned int value1, value2;
                if (!asTimeOfDay(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asTimeOfDay(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 == value2);
                return EC_Normal;
            }
            case EVR_DT:
            case EVR_DA:
            {
                time_t value1, value2;
                if (!asDate(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asDate(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 == value2);
                return EC_Normal;
            }
            case EVR_AS:
            {
                std::string str1, str2;
                uint64_t value1, value2;
                if (!asString(str1, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value1, str1))
                    return EC_IllegalParameter;
                if (!d.asString(str2, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value2, str2))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 == value2);
                return EC_Normal;
            }
            default:
            {
                std::string value1, value2;
                if (!asString(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asString(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 == value2);
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }
    OFCondition ne(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        _check_evr(ctx);

        switch (m_evr)
        {
            case EVR_TM:
            {
                unsigned int value1, value2;
                if (!asTimeOfDay(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asTimeOfDay(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 != value2);
                return EC_Normal;
            }
            case EVR_DT:
            case EVR_DA:
            {
                time_t value1, value2;
                if (!asDate(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asDate(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 != value2);
                return EC_Normal;
            }
            case EVR_AS:
            {
                std::string str1, str2;
                uint64_t value1, value2;
                if (!asString(str1, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value1, str1))
                    return EC_IllegalParameter;
                if (!d.asString(str2, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value2, str2))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 != value2);
                return EC_Normal;
            }
            default:
            {
                std::string value1, value2;
                if (!asString(value1, ctx))
                    return EC_IllegalParameter;
                if (!d.asString(value2, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value1 != value2);
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }

    OFCondition inrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const override
    {
        _check_evr(ctx);

        switch (m_evr)
        {
            case EVR_TM:
            {
                unsigned int value1, value2, value3;
                if (!asTimeOfDay(value1, ctx))
                    return EC_IllegalParameter;
                if (!d1.asTimeOfDay(value2, ctx))
                    return EC_IllegalParameter;
                if (!d2.asTimeOfDay(value3, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value2 <= value3 && value1 >= value2 && value1 <= value3);
                return EC_Normal;
            }
            case EVR_DT:
            case EVR_DA:
            {
                time_t value1, value2, value3;
                if (!asDate(value1, ctx))
                    return EC_IllegalParameter;
                if (!d1.asDate(value2, ctx))
                    return EC_IllegalParameter;
                if (!d2.asDate(value3, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value2 <= value3 && value1 >= value2 && value1 <= value3);
                return EC_Normal;
            }
            case EVR_AS:
            {
                std::string str1, str2, str3;
                uint64_t value1, value2, value3;
                if (!asString(str1, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value1, str1))
                    return EC_IllegalParameter;
                if (!d1.asString(str2, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value2, str2))
                    return EC_IllegalParameter;
                if (!d2.asString(str3, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value3, str3))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value2 <= value3 && value1 >= value2 && value1 <= value3);
                return EC_Normal;
            }
            default:
            {
                std::string value1, value2, value3;
                if (!asString(value1, ctx))
                    return EC_IllegalParameter;
                if (!d1.asString(value2, ctx))
                    return EC_IllegalParameter;
                if (!d2.asString(value3, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value2 <= value3 && value1 >= value2 && value1 <= value3);
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }

    OFCondition outrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const override
    {
        _check_evr(ctx);

        switch (m_evr)
        {
            case EVR_TM:
            {
                unsigned int value1, value2, value3;
                if (!asTimeOfDay(value1, ctx))
                    return EC_IllegalParameter;
                if (!d1.asTimeOfDay(value2, ctx))
                    return EC_IllegalParameter;
                if (!d2.asTimeOfDay(value3, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value2 < value3 && (value1 < value2 || value1 > value3));
                return EC_Normal;
            }
            case EVR_DT:
            case EVR_DA:
            {
                time_t value1, value2, value3;
                if (!asDate(value1, ctx))
                    return EC_IllegalParameter;
                if (!d1.asDate(value2, ctx))
                    return EC_IllegalParameter;
                if (!d2.asDate(value3, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value2 < value3 && (value1 < value2 || value1 > value3));
                return EC_Normal;
            }
            case EVR_AS:
            {
                std::string str1, str2, str3;
                uint64_t value1, value2, value3;
                if (!asString(str1, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value1, str1))
                    return EC_IllegalParameter;
                if (!d1.asString(str2, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value2, str2))
                    return EC_IllegalParameter;
                if (!d2.asString(str3, ctx))
                    return EC_IllegalParameter;
                if (!dicom_age_to_seconds(value3, str3))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value2 < value3 && (value1 < value2 || value1 > value3));
                return EC_Normal;
            }
            default:
            {
                std::string value1, value2, value3;
                if (!asString(value1, ctx))
                    return EC_IllegalParameter;
                if (!d1.asString(value2, ctx))
                    return EC_IllegalParameter;
                if (!d2.asString(value3, ctx))
                    return EC_IllegalParameter;
                e = somi::condition::Events(value2 < value3 && (value1 < value2 || value1 > value3));
                return EC_Normal;
            }
        }

        return EC_IllegalParameter;
    }

private:
    void _check_evr(const Context& ctx) const
    {
        if (m_evr == EVR_UNKNOWN && ctx.dset())
        {
            const somi::data::object* mo = ctx.dset();
            auto me = mo->getElement(m_path);
            if (me)
            {
                m_evr = me->getEVR();
            }
        }
    }
    mutable DcmEVR m_evr;
    std::string m_path;
    somi::dicom::Path m_path_int;
};

class DataHL7Addr : public Data
{
public:
    DataHL7Addr(std::string path) : m_path(path)
    {
    }

    DataHL7Addr(const DataHL7Addr& that) : m_path(that.m_path)
    {
    }

    std::unique_ptr<Data> clone() const override
    {
        return std::make_unique<DataHL7Addr>(*this);
    }

    DataType typeOf() const override
    {
        return DataType::string;
    }

    bool asEvents(somi::condition::Events& r, const Context& ctx) const override
    {
        return false;
    }
    bool asString(std::string& r, const Context& ctx) const override
    {
        if (!ctx.msg())
            return false;

        r = ctx.msg()->toString(m_path);

        return true;
    }
    bool asNumber(double& r, const Context& ctx) const override
    {
        std::string str;
        if (!asString(str, ctx))
            return false;
        try
        {
            r = std::stod(str);
        }
        catch (...)
        {
            return false;
        }
        return true;
    }
    bool asInteger(int64_t& r, const Context& ctx) const override
    {
        std::string str;
        if (!asString(str, ctx))
            return false;
        try
        {
            r = std::stoll(str);
        }
        catch (...)
        {
            return false;
        }
        return true;
    }
    bool asDate(time_t& t, const Context& ctx) const override
    {
        std::string str;
        if (!asString(str, ctx))
            return false;
        if (!date8601_to_epoch(t, str))
            return false;
        return true;
    }
    bool asTimeOfDay(unsigned int& t, const Context& ctx) const override
    {
        std::string str;
        if (!asString(str, ctx))
            return false;

        OFTime time1;

        if (!time1.setISOFormattedTime(str))
            return false;

        t = static_cast<unsigned int>(time1.getTimeInSeconds());
        return true;
    }
    bool asWeekOfMonth(unsigned int& t, const Context& ctx) const override
    {
        int64_t value;
        if (!asInteger(value, ctx))
            return false;
        if (value < 1 || value > 5)
            return false;
        t = static_cast<unsigned int>(value);
        return true;
    }
    bool asDayOfMonth(unsigned int& t, const Context& ctx) const override
    {
        int64_t value;
        if (!asInteger(value, ctx))
            return false;
        if (value < 1 || value > 32)
            return false;
        t = static_cast<unsigned int>(value);
        return true;
    }
    bool asDayOfWeek(unsigned int& t, const Context& ctx) const override
    {
        std::string str;
        if (!asString(str, ctx))
            return false;

        if (str.length() >= 3)
        {
            if (str == "mon")
            {
                t = 1;
            }
            else if (str == "tue")
            {
                t = 2;
            }
            else if (str == "wed")
            {
                t = 3;
            }
            else if (str == "thu")
            {
                t = 4;
            }
            else if (str == "fri")
            {
                t = 5;
            }
            else if (str == "sat")
            {
                t = 6;
            }
            else if (str == "sun")
            {
                t = 7;
            }
            else
                return false;
        }
        else
        {
            int64_t value;
            if (!asInteger(value, ctx))
                return false;
            if (value < 1 || value > 7)
                return false;
            t = static_cast<unsigned int>(value);
        }
        return true;
    }
    bool asMonthOfYear(unsigned int& t, const Context& ctx) const override
    {
        int64_t value;
        if (!asInteger(value, ctx))
            return false;
        if (value < 1 || value > 31)
            return false;
        t = static_cast<unsigned int>(value);
        return true;
    }
    OFCondition lt(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val1, val2;

        if (!asString(val1, ctx))
            return EC_IllegalParameter;

        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val1 < val2);

        return EC_Normal;
    }
    OFCondition le(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val1, val2;

        if (!asString(val1, ctx))
            return EC_IllegalParameter;

        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val1 <= val2);

        return EC_Normal;
    }
    OFCondition gt(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val1, val2;

        if (!asString(val1, ctx))
            return EC_IllegalParameter;

        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val1 > val2);

        return EC_Normal;
    }
    OFCondition ge(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val1, val2;

        if (!asString(val1, ctx))
            return EC_IllegalParameter;

        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val1 >= val2);

        return EC_Normal;
    }
    OFCondition eq(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val1, val2;

        if (!asString(val1, ctx))
            return EC_IllegalParameter;

        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val1 == val2);

        return EC_Normal;
    }
    OFCondition ne(const Data& d, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val1, val2;

        if (!asString(val1, ctx))
            return EC_IllegalParameter;

        if (!d.asString(val2, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val1 != val2);

        return EC_Normal;
    }
    OFCondition inrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val1, val2, val3;
        if (asString(val1, ctx))
            return EC_IllegalParameter;
        if (!d1.asString(val2, ctx))
            return EC_IllegalParameter;
        if (!d2.asString(val3, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val2 <= val3 && val1 >= val2 && val1 <= val3);

        return EC_Normal;
    }
    OFCondition outrange(const Data& d1, const Data& d2, const Context& ctx, somi::condition::Events& e) const override
    {
        std::string val1, val2, val3;
        if (asString(val1, ctx))
            return EC_IllegalParameter;
        if (!d1.asString(val2, ctx))
            return EC_IllegalParameter;
        if (!d2.asString(val3, ctx))
            return EC_IllegalParameter;

        e = somi::condition::Events(val2 < val3 && (val1 < val2 || val1 > val3));

        return EC_Normal;
    }

private:
    somi::hl7::Path m_path;
};

class Operator
{
public:
    virtual OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const = 0;
    virtual std::unique_ptr<Operator> clone() const = 0;
    virtual ~Operator()
    {
    }

private:
};

class OpLoader : public Operator
{
public:
    OpLoader(std::unique_ptr<Data> data) : m_data(std::move(data))
    {
    }
    OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const override
    {
        stack.push(m_data->clone());
        return EC_Normal;
    }

    std::unique_ptr<Operator> clone() const override
    {
        return std::make_unique<OpLoader>(m_data->clone());
    }

protected:
private:
    std::unique_ptr<Data> m_data;
};

class OpAND : public Operator
{
public:
    OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const override
    {
        if (stack.size() < 2)
            return makeOFCondition(
                OFM_somicond, EGrammarCond_ShortStack, OF_error, "AND operator requires two operands available on stack");

        std::unique_ptr<Data> op1(std::move(stack.top()));
        stack.pop();
        std::unique_ptr<Data> op2(std::move(stack.top()));
        stack.pop();

        somi::condition::Events b1, b2;

        if (!op1->asEvents(b1, ctx))
            return makeOFCondition(
                OFM_somicond, EGrammarCond_InvalidOperand, OF_error, "invalid operand 1 - cant be presented as boolean");

        if (!op2->asEvents(b2, ctx))
            return makeOFCondition(
                OFM_somicond, EGrammarCond_InvalidOperand, OF_error, "invalid operand 2 - cant be presented as boolean");

        stack.push(std::make_unique<DataEvent>(b1 && b2));

        return EC_Normal;
    }

    std::unique_ptr<Operator> clone() const override
    {
        return std::make_unique<OpAND>();
    }

protected:
private:
};

class OpOR : public Operator
{
public:
    OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const override
    {
        if (stack.size() < 2)
            return makeOFCondition(
                OFM_somicond, EGrammarCond_ShortStack, OF_error, "OR operator requires two operands available on stack");

        std::unique_ptr<Data> op1(std::move(stack.top()));
        stack.pop();
        std::unique_ptr<Data> op2(std::move(stack.top()));
        stack.pop();

        somi::condition::Events b1, b2;

        if (!op1->asEvents(b1, ctx))
            return makeOFCondition(
                OFM_somicond, EGrammarCond_InvalidOperand, OF_error, "invalid operand 1 - cant be presented as boolean");

        if (!op2->asEvents(b2, ctx))
            return makeOFCondition(
                OFM_somicond, EGrammarCond_InvalidOperand, OF_error, "invalid operand 2 - cant be presented as boolean");

        stack.push(std::make_unique<DataEvent>(b1 || b2));

        return EC_Normal;
    }

    std::unique_ptr<Operator> clone() const override
    {
        return std::make_unique<OpOR>();
    }

protected:
private:
};

class OpNOT : public Operator
{
public:
    OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const override
    {
        if (stack.size() < 1)
            return makeOFCondition(
                OFM_somicond, EGrammarCond_ShortStack, OF_error, "NOT operator requires one operand available on stack");

        std::unique_ptr<Data> op1(std::move(stack.top()));
        stack.pop();

        somi::condition::Events b1;

        if (!op1->asEvents(b1, ctx))
            return makeOFCondition(
                OFM_somicond, EGrammarCond_InvalidOperand, OF_error, "invalid operand 1 - cant be presented as boolean");

        stack.push(std::make_unique<DataEvent>(!b1));

        return EC_Normal;
    }

    std::unique_ptr<Operator> clone() const override
    {
        return std::make_unique<OpNOT>();
    }

protected:
private:
};

class OpCompare : public Operator
{
public:
    OpCompare(size_t token) : m_token(token)
    {
    }

    OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const override
    {
        if (stack.size() < 2)
            return makeOFCondition(
                OFM_somicond, EGrammarCond_ShortStack, OF_error, "Compare operator requires two operands available on stack");

        std::unique_ptr<Data> op2(std::move(stack.top()));
        stack.pop();
        std::unique_ptr<Data> op1(std::move(stack.top()));
        stack.pop();

        somi::condition::Events b;

        OFCondition rc;

        switch (m_token)
        {
            case conditionParser::LT:
                rc = op1->lt(*op2, ctx, b);
                break;
            case conditionParser::LE:
                rc = op1->le(*op2, ctx, b);
                break;
            case conditionParser::GT:
                rc = op1->gt(*op2, ctx, b);
                break;
            case conditionParser::GE:
                rc = op1->ge(*op2, ctx, b);
                break;
            case conditionParser::EQ:
                rc = op1->eq(*op2, ctx, b);
                break;
            case conditionParser::NE:
                rc = op1->ne(*op2, ctx, b);
                break;
        }

        if (rc.bad())
            return rc;

        stack.push(std::make_unique<DataEvent>(std::move(b)));

        return EC_Normal;
    }

    std::unique_ptr<Operator> clone() const override
    {
        return std::make_unique<OpCompare>(m_token);
    }

private:
    size_t m_token;
};

class OpInRange : public Operator
{
public:
    OpInRange()
    {
    }

    OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const override
    {
        if (stack.size() < 3)
            return makeOFCondition(OFM_somicond,
                EGrammarCond_ShortStack,
                OF_error,
                "In range operator requires three operands available on stack");

        std::unique_ptr<Data> op3(std::move(stack.top()));
        stack.pop();
        std::unique_ptr<Data> op2(std::move(stack.top()));
        stack.pop();
        std::unique_ptr<Data> op1(std::move(stack.top()));
        stack.pop();

        somi::condition::Events b;

        OFCondition rc = op1->inrange(*op2, *op3, ctx, b);

        if (rc.bad())
            return rc;

        stack.push(std::make_unique<DataEvent>(std::move(b)));

        return EC_Normal;
    }

    std::unique_ptr<Operator> clone() const override
    {
        return std::make_unique<OpInRange>();
    }
};

class OpOutRange : public Operator
{
public:
    OpOutRange()
    {
    }

    OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const override
    {
        if (stack.size() < 3)
            return makeOFCondition(OFM_somicond,
                EGrammarCond_ShortStack,
                OF_error,
                "Out range operator requires three operands available on stack");

        std::unique_ptr<Data> op3(std::move(stack.top()));
        stack.pop();
        std::unique_ptr<Data> op2(std::move(stack.top()));
        stack.pop();
        std::unique_ptr<Data> op1(std::move(stack.top()));
        stack.pop();

        somi::condition::Events b;

        OFCondition rc = op1->outrange(*op2, *op3, ctx, b);

        if (rc.bad())
            return rc;

        stack.push(std::make_unique<DataEvent>(std::move(b)));

        return EC_Normal;
    }

    std::unique_ptr<Operator> clone() const override
    {
        return std::make_unique<OpOutRange>();
    }
};

class OpRegex : public Operator
{
public:
    OpRegex(const OpRegex& that) = default;

    OpRegex(std::string exp, bool isens = false) : m_exp(exp)
    {
        try
        {
            std::regex::flag_type refl = std::regex::ECMAScript | std::regex::optimize;

            if (isens)
                refl |= std::regex::icase;

            m_pattern = std::regex(m_exp.c_str(), refl);
        }
        catch (const std::regex_error& e)
        {
            std::string tmp_msg = "Unable to compile regular expression: " + m_exp + ", " + e.what();
            throw std::invalid_argument(tmp_msg);
        }
    }

    OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const override
    {
        if (stack.size() < 1)
            return makeOFCondition(
                OFM_somicond, EGrammarCond_ShortStack, OF_error, "Like operator requires one operands available on stack");

        std::unique_ptr<Data> op(std::move(stack.top()));
        stack.pop();

        std::string str;
        if (!op->asString(str, ctx))
            return makeOFCondition(OFM_somicond, EGrammarCond_InvalidOperand, OF_error, "Failed to get operand as a string");

        somi::condition::Events b;

        try
        {
            b = somi::condition::Events(std::regex_match(str.c_str(), m_pattern));
        }
        catch (std::regex_error& e)
        {
            std::string tmp_msg = "Failed to match regular expression: " + m_exp + " -> " + str + ", " + e.what();
            return makeOFCondition(OFM_somicond, EGrammarCond_InvalidOperand, OF_error, tmp_msg.c_str());
        }

        stack.push(std::make_unique<DataEvent>(b));

        return EC_Normal;
    }

    std::unique_ptr<Operator> clone() const override
    {
        return std::make_unique<OpRegex>(*this);
    }

private:
    std::string m_exp;
    std::regex m_pattern;
};

class OpScript : public Operator
{
public:
    OpScript(const OpScript& that) = default;

    OpScript(std::string script) : script_(script)
    {
    }

    OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const override
    {
        if (!ctx.luaFactory())
        {
            return makeOFCondition(
                OFM_somicond, EGrammarCond_InternalError, OF_error, "LUA factory is not defined, can't solve condition");
        }

        std::unique_ptr<somi::lua::Interpreter> dscr = ctx.luaFactory()->allocate(ctx.logger());

        if (!dscr)
        {
            return makeOFCondition(OFM_somicond, EGrammarCond_InternalError, OF_error, "Failed to create LUA interpreter");
        }

        dscr->setExecutionTimeout(10);

        OFCondition cond = dscr->loadString(script_, "CONDITION");
        if (cond.bad())
        {
            return cond;
        }

        somi::lua::Context state(&(ctx.data()));

        /*
                if (ctx.dset())
                {
                    state.data.pushDicom("dicom", std::unique_ptr<somi::data::object>((new
           somi::data::object())->attach(*(ctx.dset()))));
                }

                if (ctx.msg())
                {
                    state.data.pushHL7("hl7", std::make_unique<deHL7Message>(*(ctx.msg())));
                }
        */
        // By default it's should be true(1)
        // state.data().pushInt("workflow.condition.flag", 1);

        cond = dscr->execute(state);

        if (cond.bad())
        {
            return cond;
        }

        int lua_cond_script_result = 1;
        state.data().take(lua_cond_script_result, "workflow.condition.flag", -1);
        stack.push(std::make_unique<DataEvent>(lua_cond_script_result));

        return EC_Normal;
    }

    std::unique_ptr<Operator> clone() const override
    {
        return std::make_unique<OpScript>(*this);
    }

private:
    std::string script_;
};


class OpExist : public Operator
{
public:
    OFCondition solve(std::stack<std::unique_ptr<Data>>& stack, const Context& ctx) const override
    {
        if (stack.size() < 1)
            return makeOFCondition(
                OFM_somicond, EGrammarCond_ShortStack, OF_error, "EXIST operator requires one operand available on stack");

        std::unique_ptr<Data> op1(std::move(stack.top()));
        stack.pop();

        somi::condition::Events b;

        op1->asEvents(b, ctx);

        stack.push(std::make_unique<DataEvent>(b));

        return EC_Normal;
    }

    std::unique_ptr<Operator> clone() const override
    {
        return std::make_unique<OpExist>();
    }
};

class Solver4 : public Solver, public conditionParserBaseListener
{
public:
    Solver4()
    {
    }

    OFCondition solve(const Context& ctx, int64_t& timeUntilTruth) const override;

    bool empty() const override
    {
        return m_code.empty();
    }

    std::unique_ptr<Solver> clone() const override
    {
        Solver4* p = new Solver4();

        for (const auto& n : m_code)
        {
            if (n)
            {
                p->m_code.push_back(n->clone());
            }
        }

        return std::unique_ptr<Solver>(p);
    }

    void clear_code()
    {
        m_code.clear();
    }

    ~Solver4() override
    {
    }

protected:
    // data
    void enterNumber(conditionParser::NumberContext* ctx) override
    {
        m_code.push_back(std::make_unique<OpLoader>(std::make_unique<DataNumber<double>>(std::stod(ctx->getText()))));
    }

    void enterString(conditionParser::StringContext* ctx) override
    {
        std::string val = somi::strutil::unescape(trim_quotes(ctx->STRING()->getText()));

        m_code.push_back(std::make_unique<OpLoader>(std::make_unique<DataString>(val)));
    }

    void enterContextdoc(conditionParser::ContextdocContext* ctx) override
    {
        std::string str = ctx->docname()->getText();
        std::string val = str.substr(1, str.length() - 2);
        m_code.push_back(std::make_unique<OpLoader>(std::make_unique<DataContextDoc>(val)));
    }

    void enterFunc(conditionParser::FuncContext* ctx) override
    {
        m_code.push_back(std::make_unique<OpLoader>(std::make_unique<DataFunction>(ctx->funcname()->getStart()->getType())));
    }

    void enterDicomaddr(conditionParser::DicomaddrContext* ctx) override
    {
        std::string str = ctx->dicompath()->getText();
        std::string val = str.substr(1, str.length() - 2);
        m_code.push_back(std::make_unique<OpLoader>(std::make_unique<DataDicomAddr>(val)));
    }

    void enterHl7addr(conditionParser::Hl7addrContext* ctx) override
    {
        std::string str = ctx->hl7path()->getText();
        std::string val = str.substr(1, str.length() - 2);
        m_code.push_back(std::make_unique<OpLoader>(std::make_unique<DataHL7Addr>(val)));
    }

    // operators
    void exitDataComparison(conditionParser::DataComparisonContext* ctx) override
    {
        auto token = ctx->matchop()->getStart()->getType();

        // force left priority of date/time event functions
        auto rt0 = ctx->getStart()->getType();
        auto rt1 = ctx->getStop()->getType();
        bool brt0 = (rt0 == conditionParser::TIMEOFDAY || rt0 == conditionParser::DAYOFWEEK
            || rt0 == conditionParser::WEEKOFMONTH || rt0 == conditionParser::DAYOFMONTH || rt0 == conditionParser::DATE);
        bool brt1 = (rt1 == conditionParser::TIMEOFDAY || rt1 == conditionParser::DAYOFWEEK
            || rt1 == conditionParser::WEEKOFMONTH || rt1 == conditionParser::DAYOFMONTH || rt1 == conditionParser::DATE);

        if (brt1 && !brt0)
        {
            switch (token)
            {
                case conditionParser::LT:
                    token = conditionParser::GE;
                    break;
                case conditionParser::LE:
                    token = conditionParser::GT;
                    break;
                case conditionParser::GT:
                    token = conditionParser::LE;
                    break;
                case conditionParser::GE:
                    token = conditionParser::LT;
                    break;
                case conditionParser::EQ:
                    break;
                case conditionParser::NE:
                    break;
            }
            auto op1(std::move(m_code.back()));
            m_code.pop_back();
            auto op2(std::move(m_code.back()));
            m_code.pop_back();
            m_code.push_back(std::move(op1));
            m_code.push_back(std::move(op2));
        }

        m_code.push_back(std::make_unique<OpCompare>(token));
    }

    void exitDataLike(conditionParser::DataLikeContext* ctx) override
    {
        auto str = ctx->MREGEX()->getText();

        // str should be something like "?/*/?", at least "//"
        assert(str.length() >= strlen("//"));

        size_t pos1 = (str[0] == 'm') ? 2 : 1;
        bool isens = str[str.length() - 1] == 'i';
        size_t pos2 = str.length() - (isens ? 2 : 1);

        m_code.push_back(std::make_unique<OpRegex>(std::string{ &str[pos1], &str[pos2] }, isens));
    }

    void exitScriptableExpression(conditionParser::ScriptableExpressionContext* ctx) override
    {
        std::string script;

        for (const auto& s : ctx->script()->SCRIPT_BODY())
        {
            script += s->getText();
        }
        somi::strutil::replaceAll(script, "\\{", "{");
        somi::strutil::replaceAll(script, "\\}", "}");

        m_code.push_back(std::make_unique<OpScript>(script));
    }

    void exitOrOperatorExpression(conditionParser::OrOperatorExpressionContext* ctx) override
    {
        m_code.push_back(std::make_unique<OpOR>());
    }

    void exitAndOperatorExpression(conditionParser::AndOperatorExpressionContext* ctx) override
    {
        m_code.push_back(std::make_unique<OpAND>());
    }

    void exitNotOperatorExpression(conditionParser::NotOperatorExpressionContext* ctx) override
    {
        m_code.push_back(std::make_unique<OpNOT>());
    }

    void exitExistOperatorExpression(conditionParser::ExistOperatorExpressionContext* ctx) override
    {
        m_code.push_back(std::make_unique<OpExist>());
    }

    void exitRangeOperatorExpression(conditionParser::RangeOperatorExpressionContext* ctx) override
    {
        if (ctx->rangeop()->getStart()->getType() == conditionParser::INRANGE)
        {
            m_code.push_back(std::make_unique<OpInRange>());
        }
        else
        {
            m_code.push_back(std::make_unique<OpOutRange>());
        }
    }

private:
    std::list<std::unique_ptr<somi::condition::Operator>> m_code;
};

OFCondition Solver4::solve(const Context& ctx, int64_t& timeUntilTruth) const
{
    if (m_code.empty())
    {
        // считаем пустое выражение истиным!
        timeUntilTruth = 0;
        return EC_Normal;
    }

    try
    {
        std::stack<std::unique_ptr<Data>> stack;
        for (const auto& c : m_code)
        {
            OFCondition rc = c->solve(stack, ctx);

            if (rc.bad())
                return rc;
        }
        if (stack.size() != 1)
            return makeOFCondition(OFM_somicond, EGrammarCond_InvalidStack, OF_error, "invalid state of the data stack");
        somi::condition::Events b;
        stack.top()->asEvents(b, ctx);
        time_t n;
        if (!b.get_next_adventure_time(ctx.event_time(), n))
        {
            timeUntilTruth = -1;
        }
        else
        {
            timeUntilTruth = n - ctx.event_time();
        }
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(OFM_somicond, EGrammarCond_InternalError, OF_error, e.what());
    }
    return EC_Normal;
}

class ExceptionErrorListener : public antlr4::BaseErrorListener
{
public:
    virtual void syntaxError(antlr4::Recognizer* recognizer,
        antlr4::Token* offendingSymbol,
        size_t line,
        size_t charPositionInLine,
        const std::string& msg,
        std::exception_ptr e) override
    {
        e = nullptr;
        std::ostringstream oss;
        oss << "line: " << line << ":" << charPositionInLine << " " << msg;
        error_msg = oss.str();
        throw antlr4::ParseCancellationException(error_msg);
    }

private:
    std::string error_msg;
};

Interpreter::Interpreter() : expression_{}, solver_(std::make_unique<Solver4>())
{
}

Interpreter::Interpreter(const std::string& expression) : expression_(expression), solver_(std::make_unique<Solver4>())
{
    std::string texpr(somi::strutil::trim(expression));
    if (texpr.empty())
        return;

    std::stringstream istr(texpr);

    antlr4::ANTLRInputStream input(istr);

    // lexer
    conditionLexer lexer(&input);
    ExceptionErrorListener lex_err_listener;

    lexer.removeErrorListeners();
    lexer.addErrorListener(&lex_err_listener);

    // tokenizer
    antlr4::CommonTokenStream tokens(&lexer);

    // parser
    conditionParser parser(&tokens);
    ExceptionErrorListener parser_err_listener;

    parser.removeErrorListeners();
    parser.addErrorListener(&parser_err_listener);

    antlr4::tree::ParseTree* tree = nullptr;

    // parse the input, can produce exception
    tree = parser.start();

    antlr4::tree::IterativeParseTreeWalker walker;
    walker.walk(reinterpret_cast<Solver4*>((solver_.get())), tree);
}

OFCondition Interpreter::solve(const Context& ctx, int64_t& timeUntilTruth) const
{
    if (solver_ == nullptr)
        return EC_IllegalCall;

    return solver_->solve(ctx, timeUntilTruth);
}

}
}