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

#ifndef NSSOMI_LOGGER_UTILS_H
#define NSSOMI_LOGGER_UTILS_H

#include <somi/logfactory.h>
#include <somi/utils/utils.h>

#include <string>
#include <memory>

namespace somi
{

namespace log
{

// класс позволяющий фиксировать в логах вызывающего время возникновения и длительность события
class StopWatch : public SomiLogger
{
public:
    StopWatch(const SomiLogger& master, std::string info, enum_somiLogLevel level = DELL_debug)
    : started_(getUpTimeMilliseconds())
    , info_(info)
    , level_(level)
    {
        master.chainLog(this);

        if (checkLevelVerbosity(level_))
        {
            class__VLOG(level_, NULL, 0, "start stop watch - %s", info_.c_str());
        }
    }

    ~StopWatch() override
    {
        if (checkLevelVerbosity(level_))
        {
            class__VLOG(level_,
                NULL,
                0,
                "finish stop watch - %s, execution time : %" PRIu64 " ms",
                info_.c_str(),
                getUpTimeMilliseconds() - started_);
        }
    }

private:
    uint64_t started_;
    std::string info_;
    enum_somiLogLevel level_;
};

}
}

#define SomiStartStopWatch(LEVEL, INFO) \
    std::unique_ptr<somi::log::StopWatch> stop_watch_; \
    if (checkLevelVerbosity(LEVEL)) \
        stop_watch_ = std::make_unique<somi::log::StopWatch>(*this, INFO, LEVEL);

#endif