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

#ifndef NSSOMI_GLOBAL_PATH_H
#define NSSOMI_GLOBAL_PATH_H

#include <string>
#include <string_view>

#include <somi/vendor.h>

const std::string& getBasePath();
const std::string& getWorkPath();
const std::string& getStoragesPath();
const std::string& getDBPath();
const std::string& getConfPath();
const std::string& getLogsPath();
const std::string& getCertsPath();
std::string getDefaultDHFile();
const std::string& getSharedDataPath();
const std::string& getRunTmpPath();
std::string getRunTmpFilePath(std::string_view filename);
const std::string& getEventsPath();
const std::string& getWorkflowWorkPath();
const std::string& getLuaCachePath();

void setBasePath(const char* basePath = NULL);

#endif  // NSSOMI_GLOBAL_PATH_H