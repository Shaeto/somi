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