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
std::string getRunSockFilePath(std::string_view filename);
const std::string& getEventsPath();
const std::string& getWorkflowWorkPath();
const std::string& getLuaCachePath();

void setBasePath(const char* basePath = NULL);

#endif  // NSSOMI_GLOBAL_PATH_H