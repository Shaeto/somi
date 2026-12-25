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

    // создаёт рабочие экземпляры каждого хранилища
    void activate();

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