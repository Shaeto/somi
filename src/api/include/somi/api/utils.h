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

#ifndef NSSOMI_API_UTILS_H
#define NSSOMI_API_UTILS_H

#include <somi/logfactory.h>
#include <somi/utils/utils.h>
#include <somi/webapi/webapi.h>
#include <json/value.h>
#include <inttypes.h>
#include <stddef.h>
#include <somi/auth/access.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace somi
{
namespace api
{

using namespace std::literals;

// класс обеспечивающий логирование временной статистики обработки запроса
class StopWatch : public SomiLogger
{
public:
    StopWatch(const SomiLogger& master, const somi::access::Credential& credential, const somi::web::HTTPRequest& req)
    {
        started_ = getUpTimeMilliseconds();
        master.chainLog(this);

        if (debugLevelVerbosity())
        {
            _somiVLOG_DEBUG("START - [%s => %s] [%s] [%s/%s/%s] [%d]",
                somi::web::to_string(req.method()).c_str(),
                req.uri().c_str(),
                req.remote_addr().c_str(),
                credential.get_auth_id().c_str(),
                credential.get_auth_role().c_str(),
                credential.get_auth_name().c_str(),
                req.path_id());

            const auto& params = req.param();

            for (const auto& [key, values] : params)
            {
                std::string s = key + "=["s;
                if (key == "password"s)
                {
                    s += "*****"sv;
                }
                else
                {
                    for (size_t i = 0; i < values.size(); i++)
                    {
                        if (i)
                            s += ","sv;
                        s += values[i];
                    }
                }
                s += "]"sv;
                _somiVLOG_DEBUG("PARAM %s", s.c_str());
            }
        }
    }

    ~StopWatch() override
    {
        if (debugLevelVerbosity())
        {
            _somiVLOG_DEBUG("FINISH, execution time : %" PRIu64 " ms", getUpTimeMilliseconds() - started_);
        }
    }

    uint64_t started() const noexcept
    {
        return started_;
    }

private:
    uint64_t started_;
};

// конвертор json в строку для логирования
std::string to_string(const Json::Value& json);

}
}
#endif