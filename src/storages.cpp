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

#include <somi/dcmdb.h>
#include <somi/storages.h>
#include <somi/storage_local.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/global_logfactory.h>
#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/net/session.h>
#include <somi/properties.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/index.h>
#include <somi/properties/storageentry.h>
#include <somi/properties/storagetable.h>
#include <somi/storagebase.h>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_set>
#include <utility>

class DcmQueryRetrieveDatabaseHandle;

SomiStorageManager::SomiStorageManager(somi::props::TableEntity<somi::props::StorageTable>& table)
: TableManager<somi::props::TableEntity<somi::props::StorageTable>>(table)
, SomiLogger(getLogStorageFactory(), SOMI_STORAGES_LOG)
{
    m_opened = false;
}

SomiStorageManager::~SomiStorageManager()
{
    close();
}

bool SomiStorageManager::open()
{
    if (m_opened)
        return true;

    m_table.addEventListener(somi::props::TableEntity<somi::props::StorageTable>::EventType::kAny,
        "SomiStorageManager",
        [this](auto event,
            const auto& index,
            const auto& entry,
            [[maybe_unused]] const auto& change_mask,
            [[maybe_unused]] const auto& entry_meta)
        {
            switch (event)
            {
                case somi::props::TableEntity<somi::props::StorageTable>::EventType::kSet:
                {
                    // для уже загруженных хранилищ обновляем свойства
                    auto storage = getStorage(index);
                    if (storage)
                    {
                        storage->setQuotaSize(entry.quotaSize);
                        storage->setQuotaHeadroomSize(entry.quotaHeadroom);
                        storage->setQuotaNumStudies(entry.quotaStudies);
                        storage->setStudyMaxLiveTime(entry.howLongKeepStudies);
                        storage->setOrderMaxLiveTime(entry.howLongKeepOrders);
                        storage->setHL7MaxLiveTime(entry.howLongKeepHl7);
                        storage->setOverwriteStudies(entry.overwriteStudies);
                        storage->setOverwriteImages(entry.overwriteObjects);
                    }
                }
                break;
                default:
                    break;
            }

            // обновляем счётчики
            switch (event)
            {
                case somi::props::TableEntity<somi::props::StorageTable>::EventType::kLoad:
                case somi::props::TableEntity<somi::props::StorageTable>::EventType::kAdd:
                    getPropertiesManager()->persistence().get_storageNumber().update(
                        [](auto& scalar)
                        {
                            scalar.storageNumber++;
                            return true;
                        });
                    break;
                case somi::props::TableEntity<somi::props::StorageTable>::EventType::kRemove:
                    getPropertiesManager()->persistence().get_storageNumber().update(
                        [](auto& scalar)
                        {
                            if (scalar.storageNumber == 0)
                                return false;
                            scalar.storageNumber--;
                            return true;
                        });
                    break;
                default:
                    break;
            }
        });

    m_opened = true;

    return true;
}

void SomiStorageManager::close()
{
    if (!m_opened)
        return;

    m_table.removeEventListener(somi::props::TableEntity<somi::props::StorageTable>::EventType::kAny, "SomiStorageManager");

    m_opened = false;
}

void SomiStorageManager::activate()
{
    // getSize делает обход и создание каждого хранилища, что нам и нужно
    (void) getSize();
}

bool SomiStorageManager::getEntryByName(
    const std::string& name, std::function<void(const index_type& index, const entry_type& entry)> reader) const
{
    return m_table.getByName(name, reader).good();
}

bool SomiStorageManager::entryExistsByName(const std::string& name) const
{
    return getEntryByName(name, nullptr);
}

OFCondition SomiStorageManager::updateStatusMessage(const index_type& index, const std::string& msg, bool failed)
{
    return m_table.update(index,
        [&msg, failed](auto, auto& entry, auto& change_mask) -> bool
        {
            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.state = failed ? somi::props::StorageEntry::State::kFAIL : somi::props::StorageEntry::State::kACTIVE;
            change_mask.set(EntryType::FieldIndex::State);
            entry.status = msg;
            change_mask.set(EntryType::FieldIndex::Status);
            return true;
        });
}

std::unique_ptr<DcmQueryRetrieveDatabaseHandle> SomiStorageManager::createDbHandler(
    const std::string& storage_name, const somi::net::DicomSession& session) const
{
    std::unique_ptr<SomiDcmDb> db = std::make_unique<SomiDcmDb>(storage_name);
    chainLog(db.get());
    db->setLogChainId(session.cid());

    db->open(session);

    return db;
}

std::shared_ptr<SomiStorage> SomiStorageManager::getStorage(const index_type& index)
{
    bool storage_entry_exists = entryExists(index);

    // if Storage object is already exists return it or destroy if settings entry is absent (someone deleted it)
    {
        std::shared_lock lock(mutex_rw_);
        auto it = m_storages.find(index);
        if (it != m_storages.end())
        {
            if (storage_entry_exists)
                return it->second;

            lock.unlock();
            std::unique_lock wlock(mutex_rw_);
            m_storages.erase(index);

            return std::shared_ptr<SomiStorage>();
        }
    }

    // no such storage in settings
    if (!storage_entry_exists)
        return std::shared_ptr<SomiStorage>();

    std::unique_lock wlock(mutex_rw_);

    // someone has already managed to create it
    auto it = m_storages.find(index);
    if (it != m_storages.end())
        return it->second;

    somi::props::StorageEntry storageEntry;

    if (!getEntry(index,
            [&storageEntry]([[maybe_unused]] const auto& entry_index, const auto& entry)
            {
                storageEntry = entry;
            }))
    {
        return std::shared_ptr<SomiStorage>();
    }

    std::shared_ptr<SomiStorage> storage;
    SomiStorageLocal* pStorage = nullptr;


    switch (storageEntry.type)
    {
        case somi::props::StorageEntry::Type::kStandard:
        {
            std::string storagesDatabaseConnection
                = getPropertiesManager()->persistence().get_storagesDatabaseConnection().get().storagesDatabaseConnection;
            if (storagesDatabaseConnection.empty())
                storagesDatabaseConnection = "dbname=" VENDOR_SPECIFIC_DATABASE;
            _somiVLOG_INFO(
                "Opening storage type=router, '%s', path='%s'...", storageEntry.name.c_str(), storageEntry.path.c_str());
            {
                pStorage = new SomiStorageLocalStandard(index, storagesDatabaseConnection);
            }
        }
        break;
        case somi::props::StorageEntry::Type::kVna:
        {
            std::string storagesDatabaseConnection
                = getPropertiesManager()->persistence().get_storagesDatabaseConnection().get().storagesDatabaseConnection;
            if (storagesDatabaseConnection.empty())
                storagesDatabaseConnection = "dbname=" VENDOR_SPECIFIC_DATABASE;
            _somiVLOG_INFO(
                "Opening storage type=vna, '%s', path='%s'...", storageEntry.name.c_str(), storageEntry.path.c_str());
            {
                pStorage = new SomiStorageLocalVNA(index, storagesDatabaseConnection);
            }
        }
        break;
        default:
            updateStatusMessage(index, "Unknown storage type", true);
            return storage;
    }

    chainLog(pStorage);

    std::string storagePath = storageEntry.path;

    if (storagePath.empty())
    {
        storagePath = getStoragesPath() + storageEntry.name;
    }

    OFCondition rc = pStorage->open(storagePath,
        storageEntry.datasetPath,
        storageEntry.metadataPath,
        storageEntry.name,
        storageEntry.uid,
        false,
        storageEntry.quotaSize,
        storageEntry.quotaHeadroom,
        storageEntry.quotaStudies,
        storageEntry.overwriteObjects,
        storageEntry.overwriteStudies,
        storageEntry.howLongKeepStudies,
        storageEntry.howLongKeepOrders);

    if (rc.bad())
    {
        pStorage->close();
        delete pStorage;

        _somiVLOG_ERR("%s", rc.text());
        updateStatusMessage(index, rc.text(), true);

        return storage;
    }

    storage.reset(pStorage);
    m_storages[index] = storage;
    updateStatusMessage(index, "", false);

    return storage;
}

std::shared_ptr<SomiStorage> SomiStorageManager::getStorageByUID(const std::string& uid)
{
    index_type index;

    if (m_table
            .getByUid(uid,
                [&index](const auto& idx, const auto&)
                {
                    index = idx;
                })
            .bad())
        return nullptr;

    return getStorage(index);
}

std::shared_ptr<SomiStorage> SomiStorageManager::getStorageByName(const std::string& name)
{
    index_type index;

    if (m_table
            .getByName(name,
                [&index](const auto& idx, const auto&)
                {
                    index = idx;
                })
            .bad())
        return nullptr;

    return getStorage(index);
}

uint64_t SomiStorageManager::getSize()
{
    uint64_t r = 0;
    std::vector<index_type> indexes;

    m_table.getEach(
        [&indexes](const auto& entry_index, [[maybe_unused]] const auto& entry) -> bool
        {
            indexes.push_back(entry_index);
            return true;
        });

    for (const auto& i : indexes)
    {
        auto s = getStorage(i);
        if (s)
            r += s->getSize();
    }

    return r;
}

unsigned long SomiStorageManager::getNumImages()
{
    unsigned long r = 0;
    std::list<std::string> names;

    m_table.getEach(
        [&names]([[maybe_unused]] const auto& entry_index, const auto& entry) -> bool
        {
            names.push_back(entry.name);
            return true;
        });

    for (const auto& n : names)
    {
        auto s = getStorage(n);
        if (s)
            r += s->getNumImages();
    }

    return r;
}

unsigned long SomiStorageManager::getNumStudies()
{
    unsigned long r = 0;
    std::list<index_type> indexes;

    m_table.getEach(
        [&indexes](const auto& entry_index, [[maybe_unused]] const auto& entry) -> bool
        {
            indexes.push_back(entry_index);
            return true;
        });

    for (const auto& i : indexes)
    {
        auto s = getStorage(i);
        if (s)
            r += s->getNumStudies();
    }

    return r;
}

std::string SomiStorageManager::getDefaultStorageName() const
{
    std::string r = "default";

    if (entryExists(r))
        return r;

    m_table.getEach(
        [&r]([[maybe_unused]] const auto& entry_index, const auto& entry) -> bool
        {
            r = entry.name;
            return false;
        });

    return r;
}

void SomiStorageManager::updateStatistics()
{
    // считываем список индексов записей статистику которых нужно пересчитать
    auto update_indexes = takeStatisticsUpdateIndexes();

    // получаем индексы всех хранилищ
    std::list<index_type> entry_indexes;
    m_table.getEach(
        [&entry_indexes](const auto& entry_index, [[maybe_unused]] const auto& entry) -> bool
        {
            entry_indexes.push_back(entry_index);
            return true;
        });

    unsigned long s_numHL7 = 0;
    unsigned long s_numImages = 0;
    unsigned long s_numStudies = 0;
    uint64_t s_size = 0;
    unsigned long s_nrr = 0;
    unsigned long s_nwr = 0;

    // обходим конфигурации всех хранилищ
    for (const auto& i : entry_indexes)
    {
        // нужно пересчитывать данные для этой записи ?
        if (update_indexes.find(i) != update_indexes.end())
        {
            // да, получаем ссылку на класс обслуживания хранилища
            auto s = getStorage(i);
            if (!s)
                continue;

            // запрашиваем статистику у хранилища
            unsigned long numHL7 = s->getNumHL7();
            unsigned long numImages = s->getNumImages();
            unsigned long numStudies = s->getNumStudies();
            uint64_t size = s->getSize();
            uint64_t nrr = s->getNumReadRequests();
            uint64_t nwr = s->getNumWriteRequests();

            s_numHL7 += numHL7;
            s_numImages += numImages;
            s_numStudies += numStudies;
            s_size += s_size;
            s_nrr += nrr;
            s_nwr += nwr;

            m_table.update(i,
                [&](auto, auto& entry, auto& change_mask) -> bool
                {
                    using EntryType = std::remove_cvref_t<decltype(entry)>;
                    bool f = false;

                    if (numHL7 != entry.hl7)
                    {
                        entry.hl7 = static_cast<unsigned int>(numHL7);
                        change_mask.set(EntryType::FieldIndex::Hl7);
                        f = true;
                    }
                    if (numImages != entry.objects)
                    {
                        entry.objects = static_cast<unsigned int>(numImages);
                        change_mask.set(EntryType::FieldIndex::Objects);
                        f = true;
                    }
                    if (numStudies != entry.studies)
                    {
                        entry.studies = static_cast<unsigned int>(numStudies);
                        change_mask.set(EntryType::FieldIndex::Studies);
                        f = true;
                    }
                    if (size != entry.size)
                    {
                        entry.size = size;
                        change_mask.set(EntryType::FieldIndex::Size);
                        f = true;
                    }
                    if (nrr != entry.readRequests)
                    {
                        entry.readRequests = nrr;
                        change_mask.set(EntryType::FieldIndex::ReadRequests);
                        f = true;
                    }
                    if (nwr != entry.writeRequests)
                    {
                        entry.writeRequests = nwr;
                        change_mask.set(EntryType::FieldIndex::WriteRequests);
                        f = true;
                    }
                    return f;
                });
        }
        else
        {
            // не нужно, берём статистику из свойств записи
            m_table.get(i,
                [&]([[maybe_unused]] const auto& entry_index, const auto& entry)
                {
                    s_numHL7 += entry.hl7;
                    s_numImages += entry.objects;
                    s_numStudies += entry.studies;
                    s_size += entry.size;
                    s_nrr += entry.readRequests;
                    s_nwr += entry.writeRequests;
                });
        }
    }

    getPropertiesManager()->persistence().get_storagesHL7().update(static_cast<unsigned int>(s_numHL7));
    getPropertiesManager()->persistence().get_storagesObjects().update(static_cast<unsigned int>(s_numImages));
    getPropertiesManager()->persistence().get_storagesStudies().update(static_cast<unsigned int>(s_numStudies));
    getPropertiesManager()->persistence().get_storagesSize().update(s_size);
}
