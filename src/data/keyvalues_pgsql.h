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

#ifndef NSSOMI_KEYVALUES_PGSQL_H
#define NSSOMI_KEYVALUES_PGSQL_H

#include <somi/data/keyvalues.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <time.h>
#include <mutex>
#include <memory>

#pragma GCC diagnostic push
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wuseless-cast"
#endif
#if defined(__clang__)
#pragma GCC diagnostic ignored "-Wc++23-attribute-extensions"
#endif
#include <pqxx/pqxx>
#pragma GCC diagnostic pop

#include <string>

namespace pqxx
{
class connection;
}  // namespace pqxx

#define PGC_DEF_LIFETIME 60

class KeyValuesPG : public somi::data::KeyValues
{
public:
    KeyValuesPG(std::string dbcon);
    ~KeyValuesPG() override;

    OFCondition open() override;

    OFCondition checkExists(const std::string& key, bool& exists) override;
    OFCondition getValue(const std::string& key, std::string& value, unsigned int lifetime) override;
    OFCondition setValue(const std::string& key, unsigned int lifetime, const std::string& value) override;

    OFCondition checkObjects() override;

protected:
    void closeDatabase();

    static OFCondition localtime_psql(time_t t, std::string& str);

private:
    std::mutex m_mutex;
    uint64_t m_last_check_time = 0;
    std::string m_conn_string;

    // connection
    std::unique_ptr<pqxx::connection> m_conn;
};

#endif  // NSSOMI_KEYVALUES_PGSQL_H