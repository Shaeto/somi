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