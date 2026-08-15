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

#ifndef NSSOMI_KEYVALUES_SQLITE_H
#define NSSOMI_KEYVALUES_SQLITE_H

#include <somi/data/keyvalues.h>
#include <dcmtk/ofstd/ofcond.h>
#include <time.h>
#include <mutex>
#include <memory>
#include <string>

namespace sqlite3x
{
class sqlite3_connection;
class sqlite3_command;
}

class KeyValuesSQLite : public somi::data::KeyValues
{
public:
    KeyValuesSQLite(const std::string& dbpath);
    ~KeyValuesSQLite() override;

    OFCondition open() override;

    OFCondition checkExists(const std::string& key, bool& exists) override;
    OFCondition getValue(const std::string& key, std::string& value, unsigned int lifetime) override;
    OFCondition setValue(const std::string& key, unsigned int lifetime, const std::string& value) override;

    OFCondition checkObjects() override;

protected:
    void closeDatabase();

private:
    // vacuum related
    time_t m_last_access_time, m_last_vacuum_time;
    int m_nVacStartHour;
    int m_nVacStartMinute;
    int m_nVacStopHour;
    int m_nVacStopMinute;
    int m_nVacNoAccess;

    bool isTimeToVacuum();
    OFCondition processVacuum();
    void registerAccess();

    std::mutex m_mutex;
    time_t m_last_check_time;

    std::string m_dbpath;
    std::unique_ptr<sqlite3x::sqlite3_connection> m_db_con;

    std::unique_ptr<sqlite3x::sqlite3_command> m_cmd_select_rec;
    std::unique_ptr<sqlite3x::sqlite3_command> m_cmd_update_rec;
    std::unique_ptr<sqlite3x::sqlite3_command> m_cmd_insert_rec;
    std::unique_ptr<sqlite3x::sqlite3_command> m_cmd_select_valid_rec;
    std::unique_ptr<sqlite3x::sqlite3_command> m_cmd_update_rec_time;

    OFCondition prepareCmd(std::unique_ptr<sqlite3x::sqlite3_command>& var, const std::string& cmd);
};

#define DEF_VACUUM_START_HR 2  // start vacuum at 2am
#define DEF_VACUUM_START_MN 0
#define DEF_VACUUM_STOP_HR 4  // stop vacuum at 4am
#define DEF_VACUUM_STOP_MN 0
#define DEF_VACUUM_TIMEOUT 24  // in hours

#endif  // NSSOMI_KEYVALUES_SQLITE_H