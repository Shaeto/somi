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

#ifndef NSSOMI_USER_DEFINED_TABLES_H
#define NSSOMI_USER_DEFINED_TABLES_H

#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <stdint.h>

namespace somi
{
namespace document
{
class Storage;
class Registry;
class Document;
}
}

#include <mutex>
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>
#include <utility>

// maximum number of cached udt requests
#define UDT_CACHE_MAX_SIZE 100

namespace somi
{

namespace data
{

class UserDefinedTable
{
public:
    UserDefinedTable(const UserDefinedTable&) = delete;
    UserDefinedTable& operator=(const UserDefinedTable&) = delete;

    UserDefinedTable(UserDefinedTable&&) = default;
    UserDefinedTable& operator=(UserDefinedTable&&) = default;

    UserDefinedTable(const somi::document::Document& document);

    std::vector<std::vector<std::string>> query(const std::string& query) const;

    /// return sha-1 digest of the table, as a hex encoded string
    std::string digest() const;

    std::vector<std::string> columns() const;

protected:
    friend class UserDefinedTables;

    /// timestamp of last validation with storage
    mutable uint64_t m_last_time_validated;

    /// document timestamp (from original document meta data)
    int64_t m_document_timestamp;

    /// urn of the original document
    std::string m_urn;

private:
    /// query result with ttl
    struct deUDT_Cache_Data
    {
        std::vector<size_t> rows;
        uint64_t access_ms = 0;
    };

    /// parsed CSV table
    std::vector<std::vector<std::string>> m_data;

    /// cached query results
    mutable std::unordered_map<std::string, deUDT_Cache_Data> m_cache;

    /// cached hash of CSV data
    mutable std::string m_digest;

    /// load CSV from the document
    bool load(const somi::document::Document& document);
};

class UserDefinedTables
{
public:
    UserDefinedTables(const std::string& base_path,
        std::shared_ptr<somi::document::Storage> storage,
        std::shared_ptr<somi::document::Registry> registry,
        unsigned int validation_interval)
    : m_storage{ storage }
    , m_registry{ registry }
    , base_path_{ base_path }
    , m_validation_interval{ validation_interval }
    {
    }

    std::vector<std::vector<std::string>> query(const std::string& udt_name, const std::string& query) const;

    /// return sha-1 digest of the table, as a hex encoded string
    std::string digest(const std::string& udt_name) const;

    /** check if the table is exists
     * @param udt_name - input, string, the name of table
     * @return bool, true if the table is exists
     */
    bool exists(const std::string& udt_name) const;

    /** create the new table
     * @param udt_name - input, string, the name of table
     * @param columns  - input, vector of string, the list of columns name
     */
    void remove(const std::string& udt_name);

    /** append the line to the table
     * @param udt_name - input, string, the name of table
     * @param data     - input, vector of colimna and value
     */
    OFCondition append(
        const std::string& udt_name, const std::vector<std::pair<std::string, std::string>>& data, char delimiter = ';');

private:
    mutable std::mutex m_mutex;
    mutable std::unordered_map<std::string, UserDefinedTable> m_tables;

    std::shared_ptr<somi::document::Storage> const m_storage;
    std::shared_ptr<somi::document::Registry> const m_registry;
    std::string const base_path_;

    /// interval in seconds how often to compare CSV and registry entry
    unsigned int const m_validation_interval;

    /// try to load document from cache or from storage, may throw exception
    UserDefinedTable& table(const std::string& udt_name) const;
};

// initialize the global udt repository
// call it once on application start
void InitUDT(const std::string& base_path,
    std::shared_ptr<somi::document::Storage> storage,
    std::shared_ptr<somi::document::Registry> registry,
    unsigned int validation_interval);

void FreeUDT();

UserDefinedTables* getUDT();

}
}
#endif
