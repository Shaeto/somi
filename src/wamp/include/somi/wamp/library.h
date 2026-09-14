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

#ifndef NSSOMI_WAMP_LIBRARY_H
#define NSSOMI_WAMP_LIBRARY_H

#include <somi/net/address.h>
#include <boost/asio/io_context.hpp>
#include <vector>
#include <memory>

class SomiLogger;
namespace boost
{
namespace asio
{
class io_context;
}  // namespace asio
}  // namespace boost

namespace bonefish
{
class wamp_routers;
}  // namespace bonefish

namespace somi
{

namespace auth
{
class provider;
}  // namespace auth

namespace wamp
{

// инициализация библиотеки и WAMP маршрутизатора
bool init(const SomiLogger& logger,
    const std::weak_ptr<somi::auth::provider>& auth_provider,
    const somi::net::Address& raw_listener,
    const somi::net::Address& ws_listener,
    unsigned int max_sessions_per_router_allowed,
    const std::string& realm,
    std::string_view somi_prefix);

// возвращает ссылку на asio контекст библиотеки
boost::asio::io_context& get_io_context();

// запуск потоков asio контекста библиотеки
bool start_io();

// запуск экземпляра сервера WAMP раутеров
bool start_server();

// запуск потоков io и сервера (start_io + start_server)
bool start();

// получение адреса WAMP TCP RAW слушателя сервера
somi::net::Address get_raw_listener_url();

// получение адреса WAMP WEBSOCKET слушателя сервера
somi::net::Address get_ws_listener_url();

// остановка WAMP сервера
bool stop_server();

// остановка потоков asio контекста библиотеки
bool stop_io();

// остановка потоков io и сервера (stop_server + stop_io);
bool stop();

// освобождение ресурсов библиотеки
void free();

}  // namespace wamp
}  // namespace somi

#endif  // NSSOMI_WAMP_LIBRARY_H