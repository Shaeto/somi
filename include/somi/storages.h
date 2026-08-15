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

#ifndef NSSOMI_STORAGES_H
#define NSSOMI_STORAGES_H

#include <string>
#include <memory>
#include <map>
#include <functional>
#include <shared_mutex>
#include <ctime>

#include <somi/logfactory.h>
#include <somi/storagebase.h>
#include <somi/dcmqrdba.h>
#include <somi/net/session.h>
#include <somi/properties.h>
#include <somi/properties/entity.h>
#include <somi/properties/storagetable.h>

class SomiStorageManager : public somi::TableManager<somi::props::TableEntity<somi::props::StorageTable>>,
                           public somi::TableStatUpdater<somi::props::StorageTable>,
                           public SomiLogger
{
public:
    SomiStorageManager(somi::props::TableEntity<somi::props::StorageTable>& table);

    ~SomiStorageManager() override;

    bool open();

    void close();

    bool getEntryByName(
        const std::string& name, std::function<void(const index_type& index, const entry_type& entry)> reader) const;

    bool entryExistsByName(const std::string& name) const;

    std::shared_ptr<SomiStorage> getStorage(const index_type& index);

    std::shared_ptr<SomiStorage> getStorageByName(const std::string& name);

    std::shared_ptr<SomiStorage> getStorageByUID(const std::string& uid);

    std::unique_ptr<DcmQueryRetrieveDatabaseHandle> createDbHandler(
        const std::string& storage_name, const somi::net::DicomSession& session) const;

    OFCondition updateStatusMessage(const index_type& index, const std::string& msg, bool failed);

    uint64_t getSize();

    unsigned long getNumImages();

    unsigned long getNumStudies();

    std::string getDefaultStorageName() const;

    void updateStatistics();

private:
    bool m_opened;
    std::shared_mutex mutex_rw_;

    std::map<index_type, std::shared_ptr<SomiStorage>> m_storages;
};

#endif  // NSSOMI_STORAGES_H