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

#ifndef NSSOMI_API_MANAGER_H
#define NSSOMI_API_MANAGER_H

#include <somi/logfactory.h>
#include <somi/webapi/webapi.h>

namespace somi
{

namespace props
{
class Persistence;
}

namespace lua
{
class Factory;
}

namespace api
{

class Properties;

// regular expressions which are defining web api parameters
#define RE_RS_PARAM_STORAGE "[\\w\\.\\-]{1,64}"
#define RE_RS_PARAM_UID "[\\w\\.]{1,128}"
#define RE_RS_PARAM_STANDARD_UID "[\\w\\.\\-]{1,128}"
#define RE_RS_PARAM_FRAMES "\\d{1,16}(?:,\\d{1,16})*"

class Manager : public SomiLogger
{
public:
    Manager(somi::props::Persistence& persistence, somi::lua::Factory* lua_factory);
    ~Manager() override;

    bool open(std::string unix_socket_path, unsigned int tcp_port_num, std::string log_path);
    void close();

    bool start();
    bool stop();

protected:
private:
    bool m_opened;
    std::string m_log_path;
    std::string m_socket_path;
    unsigned int m_tcp_port;

    std::unique_ptr<somi::web::HTTPServer> m_server;

    somi::lua::Factory* m_lua_factory;
    somi::props::Persistence& m_persistence;
    Properties* m_properties;
};

}
}
#endif
