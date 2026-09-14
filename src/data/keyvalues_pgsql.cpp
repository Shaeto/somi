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

#include "keyvalues_pgsql.h"

#include <somi/error.h>
#include <somi/data/error.h>
#include <somi/utils/utils.h>
#include <exception>

#include <pqxx/connection.hxx>
#include <pqxx/except.hxx>
#include <pqxx/isolation.hxx>
#include <pqxx/params.hxx>
#include <pqxx/prepared_statement.hxx>
#include <pqxx/result.hxx>
#include <pqxx/strconv.hxx>
#include <pqxx/transaction.hxx>
#include <pqxx/zview.hxx>

//////////////////////////////////////////////////////////////////////////

// KV manager
KeyValuesPG::KeyValuesPG(std::string dbcon)
{
    if (dbcon.length())
        m_conn_string = dbcon;
}

KeyValuesPG::~KeyValuesPG()
{
    closeDatabase();
}

OFCondition KeyValuesPG::localtime_psql(time_t t, std::string& str)
{
    struct tm timeinfo;

#ifdef _MSC_VER
    localtime_s(&timeinfo, &t);
#else
    localtime_r(&t, &timeinfo);
#endif

    char buffer[80];
    size_t r = strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);

    if (r == 0)
        return EC_IllegalParameter;

    str.assign(buffer, r);

    return EC_Normal;
}

OFCondition KeyValuesPG::checkExists(const std::string& key, bool& exists)
{
    std::unique_lock locker(m_mutex);

    if (!m_conn)
    {
        OFCondition cond = open();
        if (cond.bad())
            return cond;
    }

    try
    {
        pqxx::read_transaction rxn(*(m_conn.get()));
        pqxx::result r = rxn.exec(pqxx::prepped{ "check_value" }, pqxx::params{ key });

        if (r.size())
        {
            exists = true;
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        m_conn.reset();
        return makeOFCondition(OFM_somidata,
            ESomiData_KeyValuesGetFailed,
            OF_error,
            (std::string("broken connection to db: ") + e.what()).c_str());
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(OFM_somidata, ESomiData_KeyValuesGetFailed, OF_error, e.what());
    }

    return EC_Normal;
}

OFCondition KeyValuesPG::getValue(const std::string& key, std::string& value, unsigned int lifetime)
{
    std::unique_lock locker(m_mutex);

    if (!m_conn)
    {
        OFCondition cond = open();
        if (cond.bad())
            return cond;
    }

    try
    {
        int64_t id = -1;
        unsigned int row_lifetime;
        {
            pqxx::read_transaction rxn(*(m_conn.get()));
            pqxx::result r = rxn.exec(pqxx::prepped{ "select_value" }, pqxx::params{ key });

            if (r.size() == 0)
                return EC_SomiDataKeyValueNotFound;

            id = r.begin().at(0).as<int64_t>();
            row_lifetime = r.begin().at(1).as<unsigned int>();
            value = r.begin().at(2).as<std::string>();
        }

        unsigned int v_lifetime = lifetime > nMaximumKeyLifetime ? nMaximumKeyLifetime : lifetime;
        std::string new_expire_time;
        OFCondition cond = localtime_psql(time(0) + (v_lifetime ? v_lifetime : row_lifetime), new_expire_time);
        if (cond.bad())
            return cond;
        {
            pqxx::work txn(*(m_conn.get()));
            pqxx::result r = txn.exec(pqxx::prepped{ "update_expire" }, pqxx::params{ id, new_expire_time });
            txn.commit();
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        m_conn.reset();
        return makeOFCondition(OFM_somidata,
            ESomiData_KeyValuesGetFailed,
            OF_error,
            (std::string("broken connection to db: ") + e.what()).c_str());
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(OFM_somidata, ESomiData_KeyValuesGetFailed, OF_error, e.what());
    }

    return EC_Normal;
}

OFCondition KeyValuesPG::setValue(const std::string& key, unsigned int lifetime, const std::string& value)
{
    std::unique_lock locker(m_mutex);

    if (!m_conn)
    {
        OFCondition cond = open();
        if (cond.bad())
            return cond;
    }

    try
    {
        bool found = false;
        int64_t id = -1;
        unsigned int _lifetime = 0;
        {
            pqxx::read_transaction rxn(*(m_conn.get()));
            pqxx::result r = rxn.exec(pqxx::prepped{ "check_value" }, pqxx::params{ key });

            if (r.size())
            {
                found = true;
                id = r.begin().at(0).as<int64_t>();
                _lifetime = r.begin().at(2).as<unsigned int>();
            }
        }

        std::string expire_time;
        OFCondition cond = localtime_psql(time(0) + lifetime > 0 ? lifetime : _lifetime, expire_time);
        if (cond.bad())
            return cond;

        if (found)
        {
            pqxx::work txn(*(m_conn.get()));
            pqxx::result r = txn.exec(pqxx::prepped{ "update_value" }, pqxx::params{ id, expire_time, value });
            txn.commit();
        }
        else
        {
            std::string create_time;
            cond = localtime_psql(time(0), create_time);
            if (cond.bad())
                return cond;
            pqxx::work txn(*(m_conn.get()));
            pqxx::result r
                = txn.exec(pqxx::prepped{ "insert_value" }, pqxx::params{ create_time, expire_time, lifetime, key, value });
            txn.commit();
        }
    }
    catch (const pqxx::broken_connection& e)
    {
        m_conn.reset();
        return makeOFCondition(OFM_somidata,
            ESomiData_KeyValuesGetFailed,
            OF_error,
            ( std::string("broken connection to db: ") + e.what()).c_str());
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(OFM_somidata, ESomiData_KeyValuesGetFailed, OF_error, e.what());
    }

    return EC_Normal;
}

OFCondition KeyValuesPG::open()
{
    try
    {
        std::string conn_string = m_conn_string.length() ? m_conn_string : "dbname=somi";

        m_conn = std::make_unique<pqxx::connection>(conn_string);

        m_conn->prepare("select_value", "select recid, lifetime, data->>'value' from keyvalues where key=$1");
        m_conn->prepare("update_expire", "update keyvalues set expire=$2 where recid=$1");
        m_conn->prepare("check_value", "select recid, lifetime from keyvalues where key=$1");
        m_conn->prepare("update_value", "update keyvalues set expire=$2, data = jsonb_set(data, '{value}', $3) where id=$1");
        m_conn->prepare("insert_value",
            "insert into keyvalues (created, expire, lifetime, key, data) values ($1, $2, $3, $4, '{\"value\": $5}')");
        m_conn->prepare("remove_expired", "delete from keyvalues where expire < $1");
    }
    catch (const std::exception& e)
    {
        m_conn.reset();
        return makeOFCondition(OFM_somidata, ESomiData_KeyValuesInitFailed, OF_error, e.what());
    }

    return EC_Normal;
}

void KeyValuesPG::closeDatabase()
{
    m_conn.reset();
}

OFCondition KeyValuesPG::checkObjects()
{
    std::unique_lock locker(m_mutex);

    uint64_t now = getUpTimeSeconds();

    if (now - m_last_check_time < 10)
    {
        return EC_Normal;
    }

    if (!m_conn)
    {
        OFCondition cond = open();
        if (cond.bad())
            return cond;
    }

    try
    {
        std::string max_expire_time;
        OFCondition cond = localtime_psql(time(0), max_expire_time);
        if (cond.bad())
            return cond;

        pqxx::work txn(*(m_conn.get()));
        pqxx::result r = txn.exec(pqxx::prepped{ "remove_expired" }, pqxx::params{ max_expire_time });
        txn.commit();
    }
    catch (const pqxx::broken_connection& e)
    {
        m_conn.reset();
        return makeOFCondition(OFM_somidata,
            ESomiData_KeyValuesUpdateFailed,
            OF_error,
            ( std::string("broken connection to db: ") + e.what()).c_str());
    }
    catch (const std::exception& e)
    {
        return makeOFCondition(OFM_somidata, ESomiData_KeyValuesUpdateFailed, OF_error, e.what());
    }

    m_last_check_time = now;

    return EC_Normal;
}
