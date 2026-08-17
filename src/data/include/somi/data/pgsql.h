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
