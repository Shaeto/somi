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

#ifndef NSSOMI_DATABASE_PGSQL_CONNECTION_H
#define NSSOMI_DATABASE_PGSQL_CONNECTION_H

#include <somi/vendor.h>
#include <memory>
#include <string>

#pragma GCC diagnostic push
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wuseless-cast"
#endif
#if defined(__clang__)
#pragma GCC diagnostic ignored "-Wc++23-attribute-extensions"
#endif
#include <pqxx/pqxx>
#pragma GCC diagnostic pop

namespace pqxx
{
class connection;
}  // namespace pqxx

// PgSQL connection wrapper
class SomiPgSQLConnection
{
public:
    /* check if connection has this property
     * @param name - input, string, property name
     * @return - true if property is exists
     */
    virtual bool hasProperty(std::string name) = 0;

    /* check set value of the connection property by name
     * @param name - input, string, property name
     * @param value - input, string, property value
     */
    virtual void setProperty(std::string name, std::string value) = 0;

    /* get access to the postgresql connection
     */
    virtual pqxx::connection& operator*() = 0;

    /* ask to close this connection
     * we use it for broken connections
     */
    virtual void close() = 0;

    /** destructor
     */
    virtual ~SomiPgSQLConnection()
    {
    }

protected:
private:
};

class SomiPgSQLConnectionLocker
{
public:
    /* get access to the postgresql connection wrapper
     * @return dedePgSQLConnection
     */
    virtual SomiPgSQLConnection& operator*() = 0;

    // destructor
    virtual ~SomiPgSQLConnectionLocker()
    {
    }

protected:
private:
};

// connection pool
class SomiPgSQLConnectionPool
{
public:
    /* get the next available connection to the postgresql database
     * @param conn_params - string, defines connection options, for example "dbname=somi",
     * https://www.postgresql.org/docs/15/libpq-connect.html
     * @return a temporary connection holder
     */
    virtual std::unique_ptr<SomiPgSQLConnectionLocker> getConnection(
        std::string conn_params = "dbname=" VENDOR_SPECIFIC_DATABASE)
        = 0;

    /** destructor
     */
    virtual ~SomiPgSQLConnectionPool()
    {
    }
};

// initialize the global connection pool
// call it once on application start
void InitPgSQLPool();

// (try to) destroy the global connection pool
// call it once on application exit
void FreePgSQLPool();

// get pointer to the global pgsql connection pool
SomiPgSQLConnectionPool* GetPgSQLPool();

#endif
