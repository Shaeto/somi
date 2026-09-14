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
