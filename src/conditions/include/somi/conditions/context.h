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

#ifndef NSSOMI_CONDITIONS_CONTEXT_H
#define NSSOMI_CONDITIONS_CONTEXT_H

#include <somi/logfactory.h>
#include <somi/data/context.h>
#include <somi/data/container.h>
#include <dcmtk/ofstd/ofcond.h>
#include <time.h>
#include <string>

#include "json/value.h"

class SomiLogger;

namespace somi
{
namespace lua
{
class Factory;
}
}

namespace somi
{
namespace data {
class AutomationContainer;
class object;
}  // namespace data
namespace hl7 {
class Message;
}  // namespace hl7

namespace condition
{

class Context : public somi::data::Context
{
public:
    Context(somi::data::AutomationContainer* data,
        time_t event_time,
        time_t event_horizon,
        const SomiLogger* inlogger = nullptr,
        somi::lua::Factory* luaFactory = nullptr)
    : somi::data::Context(data)
    , m_luaFactory(luaFactory)
    , m_logger(inlogger)
    , m_event_time(event_time)
    , m_event_horizon(event_horizon)
    {
    }

    somi::lua::Factory* luaFactory() const
    {
        return m_luaFactory;
    }

    const SomiLogger* logger() const
    {
        return m_logger;
    }

    time_t event_time() const
    {
        return m_event_time;
    }

    time_t event_horizon() const
    {
        return m_event_horizon;
    }

    const somi::data::object* getDicom(std::string name) const;

    const somi::hl7::Message* getHL7(std::string name) const;

    const somi::data::object* dset() const
    {
        return getDicom("dicom");
    }

    const somi::hl7::Message* msg() const
    {
        return getHL7("hl7");
    }

    OFCondition read(const Json::Value& ctx) const;
    OFCondition read(const std::string& ctx) const;

    OFCondition store(Json::Value& ctx) const;
    OFCondition store(std::string& ctx, bool compact) const;

    std::string toString(bool compact) const;

protected:
    mutable somi::lua::Factory* m_luaFactory = nullptr;
    mutable const SomiLogger* m_logger = nullptr;

private:
    time_t m_event_time, m_event_horizon;
};

}
}
#endif  // NSSOMI_CONDITIONS_CONTEXT_H