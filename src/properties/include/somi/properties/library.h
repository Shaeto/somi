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

#ifndef NSSOMI_PROPERTIES_LIBRARY_H
#define NSSOMI_PROPERTIES_LIBRARY_H

#include <string>
#include <chrono>

namespace somi
{

namespace props
{

class Manager;
class JsonStorage;

// инициализация библиотеки
bool init(const std::string& conf_path, bool read_only, std::chrono::milliseconds update_event_freq);

// запуск процессов хранилища и менеджера свойств
bool start();

// остановка рабочих процессов библиотеки
bool stop();

// освобождение ресурсов библиотеки
void free();

}  // namespace wamp
}  // namespace somi

somi::props::Manager* getPropertiesManager();
somi::props::JsonStorage* getPropertiesStorage();

#endif  // NSSOMI_WAMP_LIBRARY_H