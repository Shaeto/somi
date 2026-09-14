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
