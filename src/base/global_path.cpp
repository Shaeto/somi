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

#include <string.h>
#include <somi/global_path.h>
#include <somi/utils/fsutils.h>
#include <stdlib.h>
#include <somi/vendor.h>
#include <filesystem>
#include <string>
#include <string_view>

static std::string g_strBasePath;
static std::string g_strDbPath;
static std::string g_strWorkPath;
static std::string g_strStoragesPath;
static std::string g_strConfigPath;
static std::string g_strLogsPath;
static std::string g_strCertsPath;
static std::string g_strSharedDataPath;
static std::string g_strRunTmpPath;
static std::string g_strRunSockPath;
static std::string g_strEventsPath;
static std::string g_strWorkflowWorkPath;
static std::string g_strLuaCachePath;

const std::string& getBasePath()
{
    return g_strBasePath;
}

const std::string& getStoragesPath()
{
    return g_strStoragesPath;
}

const std::string& getDBPath()
{
    return g_strDbPath;
}

const std::string& getConfPath()
{
    return g_strConfigPath;
}

const std::string& getLogsPath()
{
    return g_strLogsPath;
}

const std::string& getWorkPath()
{
    return g_strWorkPath;
}

const std::string& getCertsPath()
{
    return g_strCertsPath;
}

std::string getDefaultDHFile()
{
    return g_strCertsPath + "tls/dh_2048_default.pem";
}

const std::string& getSharedDataPath()
{
    return g_strSharedDataPath;
}

const std::string& getRunTmpPath()
{
    return g_strRunTmpPath;
}

std::string getRunTmpFilePath(std::string_view filename)
{
    return g_strRunTmpPath + std::string(filename);
}

std::string getRunSockFilePath(std::string_view filename)
{
    return g_strRunSockPath + std::string(filename);
}

const std::string& getEventsPath()
{
    return g_strEventsPath;
}

const std::string& getWorkflowWorkPath()
{
    return g_strWorkflowWorkPath;
}

const std::string& getLuaCachePath()
{
    return g_strLuaCachePath;
}

void setBasePath(const char* basePath /*= NULL*/)
{
    std::string pathPrefix;

    if (basePath != NULL)
    {
        pathPrefix = basePath;
    }
    else
    {
#ifdef _MSC_VER
        pathPrefix = "c:\\";
#else
        pathPrefix = "/";
#endif
    }

    somi::fsutil::addPathDelimiter(pathPrefix);

#ifdef _MSC_VER
    g_strBasePath = pathPrefix + VENDOR_SPECIFIC_PATH + std::filesystem::path::preferred_separator;
#else
    g_strBasePath = pathPrefix + "var/" VENDOR_SPECIFIC_PATH + std::filesystem::path::preferred_separator;
#endif

    const char* db_path = getenv("MEDICAL_ROUTER_DB_PATH");
    if (!db_path || !strlen(db_path))
    {
#ifdef _MSC_VER
        g_strDbPath = g_strBasePath + "db" + std::filesystem::path::preferred_separator;
#else
        g_strDbPath = pathPrefix + "var/lib/" VENDOR_SPECIFIC_PATH "/";
#endif
    }
    else
    {
        g_strDbPath = db_path;
        somi::fsutil::addPathDelimiter(g_strDbPath);
    }

    g_strConfigPath = g_strDbPath + "conf" + std::filesystem::path::preferred_separator;
    g_strCertsPath = g_strDbPath + "pki" + std::filesystem::path::preferred_separator;

#ifdef _MSC_VER
    g_strWorkPath = g_strDbPath + "work" + std::filesystem::path::preferred_separator;
    g_strStoragesPath = g_strDbPath + "storages" + std::filesystem::path::preferred_separator;
    g_strEventsPath = g_strDbPath + "events" + std::filesystem::path::preferred_separator;
    g_strWorkflowWorkPath = g_strDbPath + "workflow" + std::filesystem::path::preferred_separator;

    g_strLogsPath = g_strDbPath + "logs" + std::filesystem::path::preferred_separator;
    g_strSharedDataPath = g_strDbPath + "data" + std::filesystem::path::preferred_separator;
    g_strRunTmpPath = g_strWorkPath;
    g_strRunSockPath = g_strWorkPath;
    g_strLuaCachePath = g_strDbPath + "cache" + std::filesystem::path::preferred_separator + "lua"
        + std::filesystem::path::preferred_separator;
#else
    g_strWorkPath = pathPrefix + "var/" VENDOR_SPECIFIC_PATH "/work/";
    g_strStoragesPath = pathPrefix + "var/" VENDOR_SPECIFIC_PATH "/storages/";
    g_strEventsPath = pathPrefix + "var/" VENDOR_SPECIFIC_PATH "/events/";
    g_strWorkflowWorkPath = pathPrefix + "var/" VENDOR_SPECIFIC_PATH "/workflow/";

    g_strLogsPath = pathPrefix + "var/log/" VENDOR_SPECIFIC_PATH "/";
    g_strSharedDataPath = pathPrefix + "usr/share/" VENDOR_SPECIFIC_PATH "/";
    g_strRunTmpPath = pathPrefix + "var/run/" VENDOR_SPECIFIC_PATH "/";
    g_strRunSockPath = pathPrefix + "var/run/" VENDOR_SPECIFIC_PATH "-sock/";
    g_strLuaCachePath = pathPrefix + "var/cache/" VENDOR_SPECIFIC_PATH "/lua/";
#endif
}

// Auto initialization
// Use static local var to call automatically initialization
class __GlobalPathInit
{
public:
    __GlobalPathInit()
    {
        setBasePath();
    }
};
static __GlobalPathInit __globalPathInit;
