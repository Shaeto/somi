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