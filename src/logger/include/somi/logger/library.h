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

#ifndef NSSOMI_LOGGER_LIBRARY_H
#define NSSOMI_LOGGER_LIBRARY_H

#include <somi/logfactory.h>
#include <string>

class SomiLogStorage;
class SomiLogStorageFactory;

namespace somi
{

namespace log
{

bool Init(std::string conf_file,
    std::string log_path,
    int max_log_size,
    int rotate_count,
    std::string default_log_storage_name,
    bool enable_console);

void Free();

/// default log storage factory
SomiLogStorageFactory* getFactory();

/// default log storage
SomiLogStorage* getLogger();

/// is log engine allowed to output own internal logs to system console ?
bool isConsoleEnabled();

}
}
#endif
