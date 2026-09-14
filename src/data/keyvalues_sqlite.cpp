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

#include <dcmtk/dcmdata/dcerror.h>
#include <somi/error.h>
#include <somi/data/error.h>
#include <somi/utils/utils.h>
#include <sqlite3.h>
#include <exception>

#include "keyvalues_sqlite.h"
#include "sqlite3x.hpp"

const std::string& getDBPath();

#define SQL_SELECT_REC "select rowid, lifetime from keyvalues where key=?"
#define SQL_UPDATE_REC "update keyvalues set expire=datetime(?, 'unixepoch'), value=? where rowid=?"
#define SQL_INSERT_REC \
    "insert into keyvalues (created, expire, lifetime, key, value) values (datetime(?, 'unixepoch'), datetime(?, 'unixepoch'), ?, ?, ?)"
#define SQL_SELECT_VALID_REC "select rowid, value, lifetime from keyvalues where expire >= datetime(?, 'unixepoch') and key=?"
#define SQL_UPDATE_REC_TIME "update keyvalues set expire=datetime(?, 'unixepoch') where rowid=?"

// session manager
KeyValuesSQLite::KeyValuesSQLite(const std::string& dbpath)
: m_last_vacuum_time(0)
, m_last_check_time(0)
, m_dbpath(dbpath)
, m_cmd_select_rec(nullptr)
, m_cmd_update_rec(nullptr)
, m_cmd_insert_rec(nullptr)
, m_cmd_select_valid_rec(nullptr)
, m_cmd_update_rec_time(nullptr)
{
    // hardcoded
    //  TBD get from settings
    m_nVacStartHour = DEF_VACUUM_START_HR;
    m_nVacStartMinute = DEF_VACUUM_START_MN;
    m_nVacStopHour = DEF_VACUUM_STOP_HR;
    m_nVacStopMinute = DEF_VACUUM_STOP_MN;
    m_nVacNoAccess = DEF_VACUUM_TIMEOUT * 60 * 60;  // hrs->seconds

    // allow auto-vacuuming after router startup
    registerAccess();
}

OFCondition KeyValuesSQLite::prepareCmd(std::unique_ptr<sqlite3x::sqlite3_command>& var, const std::string& cmd)
{
    if (!m_db_con)
        return EC_IllegalCall;

    try
    {
        var = std::make_unique<sqlite3x::sqlite3_command>(*(m_db_con.get()));
        var->prepare(cmd);
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(OFM_somidata,
            ESomiData_KeyValuesInitFailed,
            OF_error,
            (std::string("Exception Occured: ") + e.what() + ", on '" + cmd + "'").c_str());
    }
    return EC_Normal;
}

KeyValuesSQLite::~KeyValuesSQLite()
{
    closeDatabase();
}

/// return true if it is good time to run auto-vacuum, must be called from mutex protected area
bool KeyValuesSQLite::isTimeToVacuum()
{
    bool bRet = false;

    time_t tNow = time(0);
    struct tm t;

#ifdef _MSC_VER
    if (localtime_s(&t, &tNow))
#else
    if (localtime_r(&tNow, &t))
#endif
    {
        // prevent auto-vacuum if there is no database updates for last XX hours
        if ((tNow - m_last_access_time) < m_nVacNoAccess)
        {
            // protect from repetitive vacuuming
            if ((tNow - m_last_vacuum_time) > (12 * 60 * 60))
            {
                // allow vacuum only at certain time of the day
                if (t.tm_hour >= m_nVacStartHour && t.tm_hour < m_nVacStopHour)
                {
                    bRet = true;
                }
            }
        }
    }

    return bRet;
}

/// start database auto-vacuuming, must be called from mutex protected area
OFCondition KeyValuesSQLite::processVacuum()
{
    if (m_db_con != nullptr)
    {
        // uint64_t tStart = getTimeMilliseconds();

        try
        {
            // start lua session database vacuuming

            m_db_con->executenonquery("VACUUM;");

            m_last_vacuum_time = time(0);
            // bRet = true;
        }
        catch (const std::exception& e)
        {
            return makeOFCondition(OFM_somidata,
                ESomiData_KeyValuesUpdateFailed,
                OF_error,
                (std::string("Exception Occured: ") + e.what() + ", on 'vacuum'").c_str());
        }

        // vacuum completed
    }
    return EC_Normal;
}

/// set last database update time, must be called from mutex protected area
void KeyValuesSQLite::registerAccess()
{
    m_last_access_time = time(0);
}

OFCondition KeyValuesSQLite::checkExists(const std::string& key, bool& exists)
{
    std::unique_lock locker(m_mutex);

    if (!m_db_con)
    {
        OFCondition cond = open();
        if (cond.bad())
            return cond;
    }

    if (m_cmd_select_rec)
    {
        try
        {
            std::string es = deSQLEscapeStr(key);
            m_cmd_select_rec->bind(1, es.c_str(), static_cast<int>(es.length()));

            sqlite3x::sqlite3_cursor cur(m_cmd_select_rec->executecursor());

            if (cur.step())
                exists = true;
            else
                exists = false;

            m_cmd_select_valid_rec->reset();
        }
        catch (const std::exception& ex)
        {
            return makeOFCondition(
                OFM_somidata, ESomiData_KeyValuesGetFailed, OF_error, (std::string("Exception Occured: ") + ex.what()).c_str());
        }
    }
    else
    {
        return makeOFCondition(
            OFM_somidata, ESomiData_KeyValuesGetFailed, OF_error, "Database is not opened or statements are not ready!");
    }

    return EC_Normal;
}

OFCondition KeyValuesSQLite::getValue(const std::string& key, std::string& value, unsigned int lifetime)
{
    std::unique_lock locker(m_mutex);

    if (!m_db_con)
    {
        OFCondition cond = open();
        if (cond.bad())
            return cond;
    }

    if (m_cmd_select_valid_rec && m_cmd_update_rec_time)
    {
        sqlite3x::int64_t rowid = 0;
        try
        {
            int row_lifetime = 0;
            std::string etime = i64to_ostr(time(0));

            m_cmd_select_valid_rec->bind(1, etime.c_str(), static_cast<int>(etime.length()));

            std::string es = deSQLEscapeStr(key);
            m_cmd_select_valid_rec->bind(2, es.c_str(), static_cast<int>(es.length()));

            sqlite3x::sqlite3_cursor cur(m_cmd_select_valid_rec->executecursor());

            if (cur.step())
            {
                rowid = cur.getint64(0);
                value = cur.getstring(1).c_str();
                row_lifetime = cur.getint(2);
                m_cmd_select_valid_rec->reset();
            }
            else
            {
                m_cmd_select_valid_rec->reset();
                return EC_SomiDataKeyValueNotFound;
            }

            unsigned int v_lifetime = lifetime > nMaximumKeyLifetime ? nMaximumKeyLifetime : lifetime;

            etime = i64to_ostr(time(0) + (v_lifetime ? v_lifetime : static_cast<unsigned int>(row_lifetime)));

            m_cmd_update_rec_time->bind(1, etime.c_str(), static_cast<int>(etime.length()));
            m_cmd_update_rec_time->bind(2, rowid);
            m_cmd_update_rec_time->executenonquery();
            m_cmd_update_rec_time->reset();
        }
        catch (const std::exception& e)
        {
            return makeOFCondition(OFM_somidata,
                ESomiData_KeyValuesGetFailed,
                OF_error,
                (std::string("Exception Occured: ") + e.what() + ", on 'prepared'").c_str());
        }
    }
    else
    {
        return makeOFCondition(
            OFM_somidata, ESomiData_KeyValuesGetFailed, OF_error, "Database is not opened or statements are not ready!");
    }

    return EC_Normal;
}

OFCondition KeyValuesSQLite::setValue(const std::string& key, unsigned int lifetime, const std::string& value)
{
    std::unique_lock locker(m_mutex);

    if (!m_db_con)
    {
        OFCondition cond = open();
        if (cond.bad())
            return cond;
    }

    registerAccess();

    if (m_db_con && m_cmd_select_rec && m_cmd_update_rec && m_cmd_insert_rec)
    {
        sqlite3x::int64_t rowid = 0;

        try
        {
            unsigned int _lifetime = lifetime > nMaximumKeyLifetime ? nMaximumKeyLifetime : lifetime;
            std::string es = deSQLEscapeStr(key);
            m_cmd_select_rec->bind(1, es.c_str(), static_cast<int>(es.length()));

            sqlite3x::sqlite3_cursor cur(m_cmd_select_rec->executecursor());

            if (cur.step())
            {
                int row_lifetime = 0;
                rowid = cur.getint64(0);
                row_lifetime = cur.getint(1);

                m_cmd_select_rec->reset();

                std::string etime = i64to_ostr(time(0) + (_lifetime ? _lifetime : static_cast<unsigned int>(row_lifetime)));

                // Update memory key

                m_cmd_update_rec->bind(1, etime.c_str(), static_cast<int>(etime.length()));
                es = deSQLEscapeStr(value);
                m_cmd_update_rec->bind(2, es.c_str(), static_cast<int>(es.length()));
                m_cmd_update_rec->bind(3, rowid);
                m_cmd_update_rec->executenonquery();
                m_cmd_update_rec->reset();
            }
            else
            {
                m_cmd_select_rec->reset();

                time_t created = time(0);

                std::string etime = i64to_ostr(created);
                m_cmd_insert_rec->bind(1, etime.c_str(), static_cast<int>(etime.length()));

                etime = i64to_ostr(created + _lifetime);
                m_cmd_insert_rec->bind(2, etime.c_str(), static_cast<int>(etime.length()));
                m_cmd_insert_rec->bind(3, static_cast<int>(_lifetime));
                es = deSQLEscapeStr(key);
                m_cmd_insert_rec->bind(4, es.c_str(), static_cast<int>(es.length()));
                es = deSQLEscapeStr(value);
                m_cmd_insert_rec->bind(5, es.c_str(), static_cast<int>(es.length()));
                m_cmd_insert_rec->executenonquery();
                m_cmd_insert_rec->reset();
            }
        }
        catch (const std::exception& ex)
        {
            return makeOFCondition(OFM_somidata,
                ESomiData_KeyValuesUpdateFailed,
                OF_error,
                (std::string("Exception Occured: ") + ex.what()).c_str());
        }
    }
    else
    {
        return makeOFCondition(
            OFM_somidata, ESomiData_KeyValuesUpdateFailed, OF_error, "Database is not opened or statements are not ready!");
    }
    return EC_Normal;
}

OFCondition KeyValuesSQLite::open()
{
    std::string query;

    try
    {
        std::string dbFilePath = m_dbpath;

        m_db_con = std::make_unique<sqlite3x::sqlite3_connection>(
            dbFilePath.c_str(), SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX);
        m_db_con->setbusytimeout(500);

        query
            = "create table if not exists keyvalues (created TIMESTAMP, expire TIMESTAMP, lifetime INTEGER, key TEXT, value TEXT)";

        m_db_con->executenonquery(query.c_str());

        query = "create unique index if not exists keyvalues_key on keyvalues (key)";

        m_db_con->executenonquery(query.c_str());

        query = "create index if not exists keyvalues_expire on keyvalues (expire)";

        m_db_con->executenonquery(query.c_str());

        query = "PRAGMA synchronous = OFF";

        m_db_con->executenonquery(query.c_str());

        // Memory Cache SQL database is opened

        OFCondition cond;

        cond = prepareCmd(m_cmd_select_rec, SQL_SELECT_REC);
        if (cond.bad())
            return cond;
        cond = prepareCmd(m_cmd_update_rec, SQL_UPDATE_REC);
        if (cond.bad())
            return cond;
        cond = prepareCmd(m_cmd_insert_rec, SQL_INSERT_REC);
        if (cond.bad())
            return cond;
        cond = prepareCmd(m_cmd_select_valid_rec, SQL_SELECT_VALID_REC);
        if (cond.bad())
            return cond;
        cond = prepareCmd(m_cmd_update_rec_time, SQL_UPDATE_REC_TIME);
        if (cond.bad())
            return cond;
    }
    catch (const std::exception& e)
    {
        m_db_con.reset();
        return makeOFCondition(OFM_somidata,
            ESomiData_KeyValuesInitFailed,
            OF_error,
            (std::string("Exception Occured: ") + e.what() + " on '" + query + "'").c_str());
    }

    return EC_Normal;
}

void KeyValuesSQLite::closeDatabase()
{
    m_cmd_select_rec.reset();
    m_cmd_update_rec.reset();
    m_cmd_insert_rec.reset();
    m_cmd_select_valid_rec.reset();
    m_cmd_update_rec_time.reset();

    m_db_con.reset();
}

OFCondition KeyValuesSQLite::checkObjects()
{
    // to reuse m_mutex
    {
        std::unique_lock locker(m_mutex);

        time_t now = time(0);

        // do not allow too often checking, 10 minutes is minimum
        if ((now - m_last_check_time) > 600)
        {
            if (m_db_con)
            {
                // remove expired records
                std::string query;

                try
                {
                    query = "delete from keyvalues where expire < datetime('" + i64to_ostr(now) + "', 'unixepoch')";

                    m_db_con->executenonquery(query.c_str());
                }
                catch (const std::exception& e)
                {
                    return makeOFCondition(
                        OFM_somidata, ESomiData_KeyValuesUpdateFailed, OF_error, (query + ": " + e.what()).c_str());
                }
            }

            m_last_check_time = now;
        }

        if (isTimeToVacuum())
        {
            processVacuum();
        }
    }
    return EC_Normal;
}
