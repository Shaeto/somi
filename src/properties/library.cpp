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

bool init(const std::string& conf_path)
{
    try
    {
        g_propertiesManager = std::make_unique<somi::props::Manager>();

        g_propertiesStorage = std::make_unique<somi::props::JsonStorage>(g_propertiesManager->persistence(), conf_path);
        g_propertiesStorage->open(false);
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
