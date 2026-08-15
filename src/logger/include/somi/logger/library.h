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
