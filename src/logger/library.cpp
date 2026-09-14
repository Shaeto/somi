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

#include <somi/logger/library.h>
#include <somi/logfactory.h>
#include <memory>

namespace somi
{

namespace log
{

/// global definitions
static std::unique_ptr<SomiLogStorageFactory> g_factory;
static SomiLogStorage* g_default_storage = nullptr;
static bool g_enable_console = false;

bool Init(std::string conf_file,
    std::string log_path,
    int max_log_size,
    int rotate_count,
    std::string default_log_storage_name,
    bool enable_console)
{
    g_enable_console = enable_console;
    if (g_factory == nullptr)
    {
        g_factory = std::make_unique<SomiLogStorageFactory>(log_path, max_log_size, rotate_count);
        if (g_factory == nullptr)
            return false;

        if (!conf_file.empty())
        {
            g_factory->open(conf_file);
            g_factory->start();
        }

        if (!default_log_storage_name.empty())
        {
            g_default_storage = g_factory->getLogStorage(default_log_storage_name);
        }
    }
    return true;
}

void Free()
{
    if (g_factory != nullptr)
    {
        g_factory->cancel();
        g_factory->join();
        g_factory.reset();

        // освобождать g_default_storage не требуется
    }
}

SomiLogStorageFactory* getFactory()
{
    return g_factory.get();
}

SomiLogStorage* getLogger()
{
    return g_default_storage;
}

bool isConsoleEnabled()
{
    return g_enable_console;
}

}
}