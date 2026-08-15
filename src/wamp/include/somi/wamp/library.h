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