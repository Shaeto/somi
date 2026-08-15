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

#include <somi/global_logfactory.h>
#include <somi/database.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <somi/logfactory.h>
#include <list>
#include <string>

class SomiStorageRouteParams;
namespace somi {
namespace dsi {
class node;
}  // namespace dsi
}  // namespace somi

SomiDatabase::SomiDatabase(const std::string& storageName) : SomiLogger(getLogStorageFactory(), SOMI_STORAGES_LOG)
{
    m_is_db_opened = false;

    setLogPrefix(storageName);

    m_storageName = storageName;
}

SomiDatabase::~SomiDatabase(void)
{
}

std::string SomiDatabase::timestampWithZone(uint64_t tms)
{
    char buf[64];

    struct tm t;
    time_t ts = tms / 1000;
    unsigned int ms = tms - ts * 1000;

#ifdef _MSC_VER
    gmtime_s(&t, &ts);
#else
    gmtime_r(&ts, &t);
#endif

    if (ms == 0)
    {
#ifdef _MSC_VER
        snprintf(buf,
            sizeof(buf) - 1,
            "%04d-%02d-%02d %02d:%02d:%02d UTC",
            t.tm_year + 1900,
            t.tm_mon + 1,
            t.tm_mday,
            t.tm_hour,
            t.tm_min,
            t.tm_sec);
#else
        snprintf(buf,
            sizeof(buf) - 1,
            "%04d-%02d-%02d %02d:%02d:%02d UTC",
            t.tm_year + 1900,
            t.tm_mon + 1,
            t.tm_mday,
            t.tm_hour,
            t.tm_min,
            t.tm_sec);
#endif
    }
    else
    {
#ifdef _MSC_VER
        snprintf(buf,
            sizeof(buf) - 1,
            "%04d-%02d-%02d %02d:%02d:%02d.%u UTC",
            t.tm_year + 1900,
            t.tm_mon + 1,
            t.tm_mday,
            t.tm_hour,
            t.tm_min,
            t.tm_sec,
            ms);
#else
        snprintf(buf,
            sizeof(buf) - 1,
            "%04d-%02d-%02d %02d:%02d:%02d.%u UTC",
            t.tm_year + 1900,
            t.tm_mon + 1,
            t.tm_mday,
            t.tm_hour,
            t.tm_min,
            t.tm_sec,
            ms);
#endif
    }
    buf[sizeof(buf) - 1] = 0;

    return buf;
}

std::string SomiDatabase::normalizeName(const std::string& name, std::string delimiters, const char* new_delim)
{
    size_t n1, n2;
    std::string str;

    n1 = name.find_first_not_of(delimiters);
    n2 = name.find_last_not_of(delimiters);

    if (n1 != std::string::npos)
    {
        char last_delim = 0;
        while (n1 <= n2)
        {
            char c = name[n1];

            if (delimiters.find_first_of(c) != std::string::npos)
            {
                if (!last_delim)
                    last_delim = new_delim ? *new_delim : c;
            }
            else
            {
                if (last_delim)
                {
                    str += last_delim;
                    last_delim = 0;
                }
                str += c;
            }
            n1++;
        }
    }

    return str;
}

bool SomiDatabase::addObject(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size)
{
    return addObjectHandler(obj, dicom_size, other_size);
}

bool SomiDatabase::removeObject(const somi::dsi::node& obj, int64_t dicom_size, int64_t other_size)
{
    return removeObjectHandler(obj, dicom_size, other_size);
}

bool SomiDatabase::addStudy(const somi::dsi::node& obj)
{
    return addStudyHandler(obj);
}

bool SomiDatabase::updateStudy(const somi::dsi::node& obj, const somi::dsi::node* prev_obj)
{
    return updateStudyHandler(obj, prev_obj);
}

bool SomiDatabase::removeStudy(const std::string& uid)
{
    return removeStudyHandler(uid);
}

bool SomiDatabase::holdStudy(const std::string& uid, bool hold)
{
    return holdStudyHandler(uid, hold);
}

bool SomiDatabase::completeStudy(const std::string& uid, uint64_t completeTime)
{
    return completeStudyHandler(uid, completeTime);
}

bool SomiDatabase::setStudyCompressed(const std::string& uid, uint64_t finishTime)
{
    return setStudyCompressedHandler(uid, finishTime);
}

bool SomiDatabase::updateStudyRoute(
    const somi::dsi::node& obj, unsigned int study_routed_status, const std::list<SomiStorageRouteParams>& routes)
{
    return updateStudyRouteHandler(obj, study_routed_status, routes);
}

OFCondition SomiDatabase::addWorkitem(const std::string& uid, const somi::dsi::node& obj)
{
    if (!uid.length())
    {
        _somiLOG_ERR("Cannot add worklist item with empty SOP Instance UID");
        return EC_ItemNotFound;
    }

    return addWorkitemHandler(uid, obj);
}

OFCondition SomiDatabase::updateWorkitem(const std::string& uid, const somi::dsi::node& obj)
{
    if (!uid.length())
    {
        _somiLOG_ERR("Cannot update worklist item using empty SOP Instance UID");
        return EC_ItemNotFound;
    }
    return updateWorkitemHandler(uid, obj);
}

OFCondition SomiDatabase::removeWorkitem(const std::string& uid)
{
    if (!uid.length())
    {
        _somiLOG_ERR("Cannot remove worklist item using empty SOP Instance UID");
        return EC_ItemNotFound;
    }
    return removeWorkitemHandler(uid);
}

bool SomiDatabase::getConfigValue(const std::string& name, std::string& value)
{
    return getConfigValueHandler(name, value);
}

bool SomiDatabase::setConfigValue(const std::string& name, const std::string& value)
{
    return setConfigValueHandler(name, value);
}
