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