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

#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/properties/json_storage.h>
#include <somi/logfactory.h>
#include <exception>
#include <memory>

// global definitions
static std::unique_ptr<somi::props::Manager> g_propertiesManager;
static std::unique_ptr<somi::props::JsonStorage> g_propertiesStorage;

namespace somi
{
namespace props
{

bool init(const std::string& conf_path, bool read_only, std::chrono::milliseconds update_event_freq)
{
    try
    {
        g_propertiesManager = std::make_unique<somi::props::Manager>(update_event_freq);

        g_propertiesStorage = std::make_unique<somi::props::JsonStorage>(g_propertiesManager->persistence(), conf_path);
        g_propertiesStorage->open(read_only);
    }
    catch (const std::exception&)
    {
        return false;
    }

    return true;
}

bool start()
{
    if (g_propertiesManager)
    {
        g_propertiesManager->start();
    }
    return true;
}

bool stop()
{
    if (g_propertiesManager)
    {
        g_propertiesManager->stop();
    }
    return true;
}

void free()
{
    stop();

    if (g_propertiesManager)
    {
        somiLOG_NOTICE("Releasing properties manager...");
        g_propertiesManager.reset();
    }

    if (g_propertiesStorage)
    {
        somiLOG_NOTICE("Releasing properties storage...");
        g_propertiesStorage.reset();
    }
}

}  // namespace props
}  // namespace somi

somi::props::Manager* getPropertiesManager()
{
    return g_propertiesManager.get();
}

somi::props::JsonStorage* getPropertiesStorage()
{
    return g_propertiesStorage.get();
}
