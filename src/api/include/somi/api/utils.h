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

    uint64_t started_;
};

// конвертор json в строку для логирования
std::string to_string(const Json::Value& json);

}
}
#endif