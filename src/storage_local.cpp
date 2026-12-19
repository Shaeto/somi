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

#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <somi/logaccess.h>
#include <somi/globals.h>
#include <somi/utils/utils.h>
#include <somi/utils/fsutils.h>
#include <somi/dicom/utils.h>
#include <somi/logfactory.h>
#include <somi/storage_local.h>
#include <somi/dsi.h>
#include <somi/routes.h>
#include <somi/queues.h>
#include <somi/aes.h>
#include <somi/utils/list.h>
#include <somi/utils/fmt.h>
#include <somi/dataobj.h>
#include <somi/automan.h>
#include <somi/action/trigger.h>
#include <somi/priors.h>
#include <somi/proxyman.h>
#include <somi/process.h>
#include <somi/messenger.h>
#include <somi/stats.h>
#include <somi/vna.h>
#include <somi/compress.h>
#include <somi/database-pgsql.h>
#include <somi/data/pgsql.h>
#include <somi/concepts.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/ofstdinc.h>
#include <dcmtk/ofstd/ofthread.h>
#include <inttypes.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <somi/database.h>
#include <somi/enums.h>
#include <somi/error.h>
#include <somi/interface/automation.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/storagebase.h>
#include <somi/storagedsk.h>
#include <somi/storages.h>

#ifdef HAVE_WINDOWS_H
#include <direct.h> /* for _mkdir() */
#endif
#include <sys/types.h>
#include <thread>
#include <chrono>
#include <exception>
#include <filesystem>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <semaphore>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace std::literals;

#define ONDISK_STUDY (reinterpret_cast<SomiStorageStudy*>(-1))

// функция сложения беззнакового и знакового с контролем переполнения
static uint64_t safe_add_offset(
    uint64_t base, int64_t offset, somi::OptionalInvocableR<void, uint64_t, int64_t> auto&& overflow = nullptr) noexcept
{
    if (offset >= 0)
    {
        return base + static_cast<uint64_t>(offset);
    }
    const uint64_t abs_offset = static_cast<uint64_t>(-(offset + 1)) + 1ULL;
    if (abs_offset > base)
    {
        somi::tryInvoke(std::forward<decltype(overflow)>(overflow), base, offset);
        return 0;
    }
    return base - abs_offset;
}

SomiStorageLocal::SomiStorageLocal(StorageType type, const SomiStorageManager::index_type& index, std::string dbcon_params)
: SomiStorageDisk(type)
, somi::parallel::worker(0)
, somi::parallel::waiting(5000)
, m_entry_index(index)
, m_dbcon_params(std::move(dbcon_params))
, m_opened{ false }
, m_overfilled{ false }
, m_quota_size{ 0 }
, m_quota_headroom{ 0 }
, m_quota_studies{ 0 }
, m_quota_images{ 0 }
, m_study_max_live_time{ 0 }
, m_order_max_live_time{ 0 }
, m_hl7_max_live_time{ 0 }
, m_overwriteImages{ true }
, m_overwriteStudies{ false }
, m_numStudies{ 0 }
, m_numImages{ 0 }
, m_numHL7{ 0 }
, m_size{ 0 }
{
    m_force_remove_obsolete_studies = false;
    m_force_remove_obsolete_orders = false;
    m_checkRequestsList = NULL;
    m_manageRequestsList = NULL;
    m_db = NULL;
    m_bIncomingEnabled = true;
    m_run_study_migration = false;
    m_run_order_migration = false;
}

SomiStorageLocal::~SomiStorageLocal(void)
{
    SomiStorageLocal::free();
}

void SomiStorageLocal::close()
{
    free();
}

void SomiStorageLocal::remove()
{
    if (m_db)
    {
        m_db->remove();
    }
    else
        _somiLOG_ERR("Database is closed cant remove it now");
}

void SomiStorageLocal::free()
{
    if (!m_opened)
        return;

    m_opened = false;

    // cancel active storage thread
    SomiStorageLocal::cancel();
    // wait for thread
    somi::parallel::worker::join();
    // free list of requests
    getRequestedStorageSize();
    freeManageStudyRequestList();

    closeStudyDatabase();

    studies_hash_map::iterator it;
    for (it = m_active_studies.begin(); it != m_active_studies.end(); ++it)
    {
        SomiStorageStudy* study = (*it).second;
        // last call for meta data flushing
        if (!study->isStorageItemRemoved())
            study->flushChanges();
        delete study;
    }
    m_active_studies.clear();
    _somiVLOG_DEBUG("Storage [%s] is ::closed", m_name.c_str());
}

OFCondition SomiStorageLocal::open(const std::string& path,
    const std::string& datasetPath,
    const std::string& metadataPath,
    const std::string& name,
    const std::string& guid,
    bool validate,
    uint64_t quotaSize,
    uint64_t quotaHeadroom,
    unsigned long quotaStudies,
    bool overwriteImages,
    bool overwriteStudies,
    unsigned int studyMaxLiveTime,
    unsigned int orderMaxLiveTime)
{
    if (m_opened)
        return EC_IllegalCall;

    m_uid = guid;
    m_name = name;
    m_quota_size.store(quotaSize, std::memory_order_relaxed);
    m_quota_headroom.store(quotaHeadroom, std::memory_order_relaxed);
    m_quota_studies.store(quotaStudies, std::memory_order_relaxed);
    m_overwriteImages.store(overwriteImages, std::memory_order_relaxed);
    m_overwriteStudies.store(overwriteStudies, std::memory_order_relaxed);
    m_study_max_live_time.store(studyMaxLiveTime, std::memory_order_relaxed);
    m_order_max_live_time.store(orderMaxLiveTime, std::memory_order_relaxed);
    m_run_study_migration = validate;
    m_run_order_migration = validate;

    setLogPrefix(m_name);

    _somiVLOG_INFO("Opening storage '%s:%s:%s' force study validation=%d, order validation=%d",
        path.c_str(),
        datasetPath.c_str(),
        metadataPath.c_str(),
        static_cast<int>(m_run_study_migration),
        static_cast<int>(m_run_order_migration));

    if (!SomiStorageDisk::open(true, path, datasetPath, metadataPath))
    {
        return makeOFCondition(OFM_somistor, EStorage_OpenFailed, OF_error, "Failed to open disk storage");
    }

    if (!openStudyDatabase())
    {
        return makeOFCondition(OFM_somistor, EStorage_OpenFailed, OF_error, "Failed to open SQL database");
    }

    migrate_database();

    m_opened = true;

    int64_t dicom_storage_size = 0, other_storage_size = 0;

    // get number of studies and storage size here

    unsigned long numStudies = m_db->getNumberOfStudies();
    unsigned long numImages = m_db->getNumberOfImages(&dicom_storage_size, &other_storage_size);

    _somiVLOG_INFO("Found %lu studies, %lu images, %" PRIi64 " dicom bytes, %" PRIi64 " other bytes",
        numStudies,
        numImages,
        dicom_storage_size,
        other_storage_size);

    changeSizes(static_cast<long>(numStudies), static_cast<long>(numImages), 0, dicom_storage_size + other_storage_size);

    checkStorageSize(0);

    return start(std::string("stor_") + m_name) == 0 ? EC_Normal : EC_InternalError;
}

// returns false if no more unregistered studies found
bool SomiStorageLocal::find_lost_studies(unsigned int limit)
{
    _somiLOG_INFO("migration loop begin");
    if (m_study_migration_list.IsEmpty())
    {
        // load list of studies from disk storage
        loadListOfStudies(m_study_migration_list);
        _somiVLOG_WARN("Found %u folders for migration", static_cast<unsigned int>(m_study_migration_list.GetCount()));
        m_study_migration_list.Start();
    }

    int studies_migrated = 0;
    int object_counter = 0;

    uint64_t migration_loop_started = getUpTimeSeconds();

    while (!try_wait() && (limit == 0 || (getUpTimeSeconds() - migration_loop_started) <= limit))
    {
        std::string studyUid, studyPath;
        if (!m_study_migration_list.Next(studyUid, studyPath))
        {
            _somiLOG_DEBUG("Migration list is empty now");
            return false;
        }

        /*
            unsigned int num_objects = 0;
            uint64_t dicom_size = 0, other_size = 0;

            bool studyExists = m_db->getStudySize(studyUid, num_objects, dicom_size, other_size))
        */
        if (!m_db->isStudyExists(studyUid))
        {
            if (somi::fsutil::pathExists(studyPath, 2))
            {
                SomiStorageStudyLocal study(studyUid, getAES()->get_aeDefaultSupportedCharacterSet());

                chainLog(&study);

                std::string datasetPath = calcStudyDatasetPath(studyUid);
                std::string metadataPath = calcStudyMetadataPath(studyUid);

                if (study.open(datasetPath, metadataPath, false, false))
                {
                    std::vector<somi::storage::ObjectInfo> images;

                    m_db->addStudy(*study.getIndex());

                    std::list<SomiStorageRouteParams> plist;

                    if (study.getRoutingInfo(plist))
                    {
                        m_db->updateStudyRoute(*study.getIndex(), study.getRouteStatus(), plist);
                    }

                    study.getListOfImages(images);
                    _somiVLOG_WARN("Register study %s (%u objects) in database",
                        study.getUID().c_str(),
                        static_cast<unsigned int>(images.size()));

                    uint64_t study_dicom_size = 0, study_other_size = 0;
                    int study_num_objects = 0;

                    for (const auto& v : images)
                    {
                        std::unique_ptr<SomiStorageImage> image = study.allocImage(true, v.uid, true);
                        if (image)
                        {
                            uint64_t dicom_fileSize, dsi_fileSize;
                            if (!somi::fsutil::getFileSize(image->getPathDicom(), &dicom_fileSize))
                            {
                                dicom_fileSize = 0;
                            }
                            if (!somi::fsutil::getFileSize(image->getPathDSI(), &dsi_fileSize))
                            {
                                dsi_fileSize = 0;
                            }
                            m_db->addObject(
                                *image->getDSI(), static_cast<int64_t>(dicom_fileSize), static_cast<int64_t>(dsi_fileSize));

                            object_counter++;

                            study_num_objects++;
                            study_dicom_size += dicom_fileSize;
                            study_other_size += dsi_fileSize;
                        }
                        else
                        {
                            _somiVLOG_ERR("sic! invalid image entry %s", v.uid.c_str());
                        }
                    }

                    changeSizes(1, study_num_objects, 0, static_cast<long>(study_dicom_size + study_other_size));

                    studies_migrated++;
                }
                else
                {
                    _somiVLOG_ERR("Failed to open study %s:%s", studyUid.c_str(), studyPath.c_str());
                }
            }
            else
            {
                _somiVLOG_ERR("Invalid study record %s", studyPath.c_str());
            }
        }
        else
        {
            _somiVLOG_INFO("Study %s:%s is already registered", studyUid.c_str(), studyPath.c_str());
        }
    }
    //    m_db->waitQueue();
    _somiVLOG_INFO("Path %s, migrated %u studies, %u objects",
        m_path.c_str(),
        static_cast<unsigned int>(studies_migrated),
        static_cast<unsigned int>(object_counter));

    _somiLOG_INFO("migration loop end");

    return true;
}

bool SomiStorageLocal::find_lost_workitems(unsigned int limit)
{
    _somiLOG_INFO("migration loop begin");
    if (m_order_migration_list.IsEmpty())
    {
        // load list of orders from disk storage
        loadListOfWorkitems(m_order_migration_list);
        _somiVLOG_WARN("Found %u workitems for migration", static_cast<unsigned int>(m_order_migration_list.GetCount()));
        m_order_migration_list.Start();
    }

    std::string name, value;

    uint64_t migration_loop_started = getUpTimeSeconds();

    while (!try_wait() && (limit == 0 || (getUpTimeSeconds() - migration_loop_started) <= limit))
    {
        if (!m_order_migration_list.Next(name, value))
        {
            _somiLOG_DEBUG("Migration list is empty now");
            return false;
        }

        somi::dsi::node obj;

        if (obj.read(value, true).good())
        {
            OFCondition cond = m_db->addWorkitem(name, obj);

            if (cond.bad())
            {
                _somiVLOG_WARN("Failed to migrate (register) order %s:%s [%s]", name.c_str(), value.c_str(), cond.text());
            }
        }
        else
        {
            _somiVLOG_WARN("Failed to migrate (read) order %s:%s", name.c_str(), value.c_str());
        }
    }

    _somiLOG_INFO("migration loop end");

    return true;
}

std::string SomiStorageLocal::getStatusMessage() const
{
    if (m_overfilled)
    {
        return "overfilled";
    }

    std::shared_lock lock(m_mutexState);

    return m_status_message;
}

void SomiStorageLocal::migrate_database()
{
    std::string value;
    std::string name = "migrated_" + m_name;

    m_db->getConfigValue(name, value);

    if (value != "yes")
    {
        _somiVLOG_WARN("Empty database, run migration process (%s)", value.c_str());

        m_run_study_migration = true;

        std::unique_lock locker(m_mutexState);
        if (!m_status_message.length())
        {
            m_status_message = "migrating...";
        }
    }

    name = "migratedorders_" + m_name;

    value = "";
    m_db->getConfigValue(name, value);

    if (value != "yes")
    {
        _somiVLOG_WARN("Empty orders database, run migration process (%s)", value.c_str());

        m_run_order_migration = true;

        std::unique_lock locker(m_mutexState);
        if (!m_status_message.length())
        {
            m_status_message = "migrating...";
        }
    }
}

void SomiStorageLocal::askToCheckStorageSize(uint64_t delta)
{
    if (!m_opened)
        return;

    m_checkStorageRequestsMutex.lock();
    _checkStorageRequest* request = new _checkStorageRequest();
    request->size = delta;
    request->next = m_checkRequestsList;

    m_checkRequestsList = request;
    m_checkStorageRequestsMutex.unlock();

    wakeup();
}

void SomiStorageLocal::askToRemoveObsoleteStudies()
{
    if (!m_opened)
        return;

    m_force_remove_obsolete_studies = true;

    // wakeup();
}

void SomiStorageLocal::askToRemoveObsoleteOrders()
{
    if (!m_opened)
        return;

    m_force_remove_obsolete_orders = true;
}

bool SomiStorageLocal::checkStudyDeleteRequested(const std::string& uid) const
{
    std::unique_lock locker(m_manageStudyRequestsMutex);

    const _manageStudyRequest* ptr = m_manageRequestsList;
    while (ptr)
    {
        if (ptr->studyUid == uid && ptr->action == SMA_Remove)
            return true;
        ptr = ptr->next;
    }
    return false;
}

void SomiStorageLocal::askToDeleteStudy(
    const std::string& studyUid, [[maybe_unused]] const std::string& seriesUid, [[maybe_unused]] const std::string& objectUid)
{
    if (!m_opened || !studyUid.length())
        return;

    _somiVLOG_WARN("Remove study request: UID='%s'", studyUid.c_str());

    m_manageStudyRequestsMutex.lock();
    _manageStudyRequest* request = new _manageStudyRequest();
    request->studyUid = studyUid;
    request->action = SMA_Remove;
    request->next = m_manageRequestsList;

    m_manageRequestsList = request;
    m_manageStudyRequestsMutex.unlock();

    wakeup();
}

void SomiStorageLocal::askToHoldStudy(const std::string& studyUid)
{
    if (!m_opened || !studyUid.length())
        return;

    _somiVLOG_WARN("Hold study request: UID='%s'", studyUid.c_str());

    m_manageStudyRequestsMutex.lock();
    _manageStudyRequest* request = new _manageStudyRequest();
    request->studyUid = studyUid;
    request->action = SMA_Hold;
    request->next = m_manageRequestsList;

    m_manageRequestsList = request;
    m_manageStudyRequestsMutex.unlock();

    wakeup();
}

void SomiStorageLocal::askToUnholdStudy(const std::string& studyUid)
{
    if (!m_opened || !studyUid.length())
        return;

    _somiVLOG_WARN("Unhold study request: UID='%s'", studyUid.c_str());

    m_manageStudyRequestsMutex.lock();
    _manageStudyRequest* request = new _manageStudyRequest();
    request->studyUid = studyUid;
    request->action = SMA_Unhold;
    request->next = m_manageRequestsList;

    m_manageRequestsList = request;
    m_manageStudyRequestsMutex.unlock();

    wakeup();
}

bool SomiStorageLocal::setCompleteStudy(SomiStorageStudy& study)
{
    if (study.setComplete())
    {
        m_db->completeStudy(study.getUID(), getTimeMilliseconds());
        return true;
    }

    return false;
}

bool SomiStorageLocal::setStudyCompressed(const std::string& studyUid, bool value)
{
    uint64_t compressed = getTimeMilliseconds();

    SomiStorageStudy* study = getStudy(studyUid, true);
    if (study)
    {
        SomiStorageItemLocker lock(study, false, true, true);

        if (!study->setCompressed(value))
            return false;
    }

    return m_db ? m_db->setStudyCompressed(studyUid, compressed) : false;
}

bool SomiStorageLocal::setHoldStudy(SomiStorageStudy& study, unsigned int value)
{
    if (study.setHold(value))
    {
        m_db->holdStudy(study.getUID(), value);
        return true;
    }

    return false;
}

bool SomiStorageLocal::closeStudyRoutePath(SomiStorageStudy& study, const std::string& routeUid, const char* reason)
{
    bool r = study.closeRoutePath(routeUid, reason);

    // small portion of Torgo's Executive Powder

    // user want to hold fully or partially unrouted studies
    if (getUnroutedStudyMode() == usm_hold)
    {
        // check currect on hold status
        unsigned int is_onhold = study.isOnHold();
        // get current study route status
        unsigned int status = study.getRouteStatus();
        // fully or partially failed ?
        if (status == 3 || status == 4)
        {
            // put it on hold if didn't set it before
            if (is_onhold == 0)
            {
                // set "auto hold" status flag
                setHoldStudy(study, 2);
                _somiVLOG_WARN("Put study %s on hold", study.getUID().c_str());
            }
        }
        else
        {
            // hmm, study is router ?
            if (is_onhold == 2)
            {
                // drop hold study if it was set from this cool algorithm
                setHoldStudy(study, 0);
                _somiVLOG_WARN("Release study %s hold status", study.getUID().c_str());
            }
        }
    }

    return r;
}

uint64_t SomiStorageLocal::getRequestedStorageSize()
{
    uint64_t size = 0;
    m_checkStorageRequestsMutex.lock();
    while (m_checkRequestsList)
    {
        size += m_checkRequestsList->size;
        _checkStorageRequest* ptr = m_checkRequestsList;
        m_checkRequestsList = m_checkRequestsList->next;
        delete ptr;
    }
    m_checkStorageRequestsMutex.unlock();

    return size;
}

void SomiStorageLocal::freeManageStudyRequestList()
{
    std::unique_lock locker(m_manageStudyRequestsMutex);

    while (m_manageRequestsList)
    {
        _manageStudyRequest* ptr = m_manageRequestsList;
        m_manageRequestsList = m_manageRequestsList->next;
        delete ptr;
    }
}

bool SomiStorageLocal::tryToManageRequestedStudies()
{
    SomiStorageStudyLocal* study = NULL;

    m_manageStudyRequestsMutex.lock();
    _manageStudyRequest *ptr = m_manageRequestsList, *nptr, *list = NULL, *last = NULL;
    m_manageRequestsList = NULL;
    m_manageStudyRequestsMutex.unlock();

    while (ptr)
    {
        nptr = ptr->next;

        switch (ptr->action)
        {
            case SMA_Remove:
                switch (tryRemoveStudy(ptr->studyUid))
                {
                    case delFailed:
                    case delUnknown:
                    case delSuccessful:
                        delete ptr;
                        break;
                    case delBusy:
                        // okay, np, will try later :)
                        if (!last)
                            last = ptr;
                        ptr->next = list;
                        list = ptr;
                        break;
                }
                break;
            case SMA_Hold:
            case SMA_Unhold:
                switch (tryGetStudy(ptr->studyUid, true, &study))
                {
                    case entSuccessful:
                        if (ptr->action == SMA_Hold)
                        {
                            bool bHoldRet = setHoldStudy(*study, 1);

                            if (bHoldRet)
                            {
                                somiVLOG_AUDIT("Put study %s:%s [%s] on hold",
                                    getName().c_str(),
                                    ptr->studyUid.c_str(),
                                    study->getStudyDetails().c_str());
                            }
                            else
                            {
                                somiVLOG_AUDIT("FAILED to put study %s:%s [%s] on hold",
                                    getName().c_str(),
                                    ptr->studyUid.c_str(),
                                    study->getStudyDetails().c_str());
                            }
                        }
                        else
                        {
                            bool bHoldRet = setHoldStudy(*study, 0);

                            if (bHoldRet)
                            {
                                somiVLOG_AUDIT("Remove study %s:%s [%s] from hold",
                                    getName().c_str(),
                                    ptr->studyUid.c_str(),
                                    study->getStudyDetails().c_str());
                            }
                            else
                            {
                                somiVLOG_AUDIT("FAILED to remove study %s:%s [%s] from hold",
                                    getName().c_str(),
                                    ptr->studyUid.c_str(),
                                    study->getStudyDetails().c_str());
                            }
                        }
                        delete ptr;
                        study->unlock(true);
                        break;
                    case entUnknown:
                        delete ptr;
                        break;
                    case entBusy:
                        // okay, np, will try later :)
                        if (!last)
                            last = ptr;
                        ptr->next = list;
                        list = ptr;
                        break;
                }
                break;
        }
        ptr = nptr;
    }

    if (last)
    {
        m_manageStudyRequestsMutex.lock();
        last->next = m_manageRequestsList;
        m_manageRequestsList = list;
        m_manageStudyRequestsMutex.unlock();
        return true;
    }
    return false;
}

bool SomiStorageLocal::openStudyDatabase()
{
    std::string query;

    try
    {
        std::string dbFilePath = m_path + "studies.db";

        if (somi::fsutil::pathExists(dbFilePath))
        {
            _somiVLOG_INFO("Removing %s", dbFilePath.c_str());
            somi::fsutil::removeFileDir(dbFilePath);
        }

        m_db = new SomiDatabasePgSQL(m_name, *(GetPgSQLPool()), m_dbcon_params);
        (reinterpret_cast<SomiDatabasePgSQL*>(m_db))->open(true);

        int num_tries = 1;

        while (true)
        {
            if (m_db->isDbConnected())
            {
                break;
            }
            if (cancelled() || --num_tries <= 0)
            {
                delete m_db;
                m_db = NULL;
                return false;
            }
            _somiLOG_WARN("Waiting for SQL DB backend...");
            deSleep(1000);
        }
        // temp solution - hold unexisting study to create storage record
        m_db->holdStudy("", false);
    }
    catch (STD_NAMESPACE exception& ex)
    {
        _somiVLOG_ERR("Exception Occured: %s, on '%s'", ex.what(), query.c_str());
        if (m_db)
        {
            delete m_db;
            m_db = NULL;
        }
    }

    return m_db != NULL;
}

void SomiStorageLocal::closeStudyDatabase()
{
    if (m_db)
    {
        delete m_db;
        m_db = NULL;
    }
    _somiLOG_INFO("SQL database closed");
}

void SomiStorageLocal::processIncomingImages()
{
    std::vector<std::string> files;
    somi::list params;
    int completeMode = 60;

    if (!m_bIncomingEnabled)
        return;

    std::string filePath = m_path + "upload";

    somi::fsutil::readDirectory(filePath, files);

    params.Add("caller", "dicom://localhost/somi.uploader", true);
    params.Add("callee", "dicom://localhost/upload.processor", true);
    params.Add("complete_mode", completeMode, true);

    std::string def_charset = getAES()->get_aeDefaultSupportedCharacterSet();
    if (!def_charset.empty())
        params.Add("def_charset", def_charset, true);

    for (const auto& name : files)
    {
        std::string fileName = filePath + std::filesystem::path::preferred_separator + name;

        _somiVLOG_WARN("processing uploaded image: %s", name.c_str());

        std::string objStudyUID;
        somi::list imgParams = params;
        uint64_t fileSize = 0;
        uint64_t fileMTime = 0;

        if (somi::fsutil::getFileSize(fileName, &fileSize))
        {
            imgParams.Add64("s1", fileSize, true);
        }

        if (somi::fsutil::getFileMTimeMillis(fileName, fileMTime))
        {
            imgParams.Add64("t1", fileMTime, true);
        }

        auto dataset = std::make_unique<somi::data::object>(new DcmFileFormat(), m_name.c_str(), true);
        OFCondition cond = dataset->getDff()->loadFile(fileName, EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect);
        if (cond.good())
        {
            newObject(somi::net::DicomSession(0,
                          somi::net::Address(somi::net::Scheme::Type::http,
                              somi::net::Host("127.0.0.1"),
                              somi::net::Port(-1),
                              somi::net::Path("somi.uploader")),
                          somi::net::Address(somi::net::Scheme::Type::http,
                              somi::net::Host(""),
                              somi::net::Port(-1),
                              somi::net::Path("upload.processor"))),
                std::move(dataset),
                imgParams,
                NULL,
                NULL,
                &objStudyUID);

            if (getDataProcessor() && objStudyUID.length())
                getDataProcessor()->taskCompleteStudy(m_name, objStudyUID, "", completeMode /*for now complete in 60 sec*/);
        }
        else
        {
            _somiVLOG_ERR("Can't open dicom file '%s', %s", fileName.c_str(), cond.text());
        }


        if (!somi::fsutil::removeFileDir(fileName, true))
        {
            _somiVLOG_ERR(
                "Failed to remove uploaded image: %s, this storage stops incoming image processing, please check system logs and restart service",
                name.c_str());
            m_bIncomingEnabled = false;
        }
    }
}

void SomiStorageLocal::changeSizes(long delta_studies, long delta_images, long delta_hl7, int64_t delta_size)
{
    if (!m_opened)
        return;

    {
        std::unique_lock locker(m_mutexState);

        if (debugLevelVerbosity() && (delta_studies || delta_images || delta_hl7 || delta_size))
        {
            _somiVLOG_DEBUG("Change storage statistics studies=%lu, images=%lu, size=%" PRIu64
                            ", delta-studies=%ld, delta-images=%ld, delta-hl7=%ld delta-size=%" PRIi64,
                m_numStudies.load(std::memory_order_relaxed),
                m_numImages.load(std::memory_order_relaxed),
                m_size.load(std::memory_order_relaxed),
                delta_studies,
                delta_images,
                delta_hl7,
                delta_size);
        }

        m_size = safe_add_offset(m_size,
            delta_size,
            [this](uint64_t base, int64_t offset)
            {
                _somiVLOG_WARN("Alarm, known size of studies is < 0, m_size = %" PRIu64 ", delta = %" PRIi64, base, offset);
            });

        m_numStudies = safe_add_offset(m_numStudies,
            delta_studies,
            [this](uint64_t base, int64_t offset)
            {
                _somiVLOG_WARN("Alarm, known number of studies is < 0, num = %" PRIu64 ", delta = %" PRIi64, base, offset);
            });

        m_numImages = safe_add_offset(m_numImages,
            delta_images,
            [this](uint64_t base, int64_t offset)
            {
                _somiVLOG_WARN("Alarm, known number of images is < 0, num = %" PRIu64 ", delta = %" PRIi64, base, offset);
            });

        m_numHL7 = safe_add_offset(m_numHL7,
            delta_hl7,
            [this](uint64_t base, int64_t offset)
            {
                _somiVLOG_WARN("Alarm, known number of HL7 is < 0, num = %" PRIu64 ", delta = %" PRIi64, base, offset);
            });
    }

    if (delta_studies || delta_images || delta_hl7 || delta_size)
        getStorageManager()->updateEntryStatistics(m_entry_index);

#if 0
// disable this check it is too expensive for on field debugging
#if _DEBUG
    if (!delta_studies && !delta_images && !delta_size)
    {
        int64_t dicom_storage_size = 0, other_storage_size = 0;

        unsigned long numStudies = m_db->getNumberOfStudies();
        unsigned long numImages = m_db->getNumberOfImages(&dicom_storage_size, &other_storage_size);

        if (m_numImages != numImages || m_numStudies != numStudies || m_size != (dicom_storage_size + other_storage_size))
        {
            _somiVLOG_ERR("ALARM (db=stat) %lu=%lu %lu=%lu %" PRIu64 "=%" PRId64, m_numStudies, numStudies, m_numImages, numImages, m_size, dicom_storage_size + other_storage_size);
        }
    }
#endif
#endif
}

uint64_t SomiStorageLocal::getSize() const
{
    return m_size.load(std::memory_order_relaxed);
}

unsigned long SomiStorageLocal::getNumStudies(void) const
{
    return m_numStudies.load(std::memory_order_relaxed);
}

unsigned long SomiStorageLocal::getNumHL7(void) const
{
    return m_numHL7.load(std::memory_order_relaxed);
}

unsigned long SomiStorageLocal::getNumImages(void) const
{
    return m_numImages.load(std::memory_order_relaxed);
}

void SomiStorageLocal::checkStorageSize(uint64_t delta)
{
    if (!m_opened)
        return;

    uint64_t disk_free_bytes, disk_total_bytes;

    if (somi::fsutil::getDiskSizeInfo(m_path, &disk_total_bytes, &disk_free_bytes))
    {
        uint64_t auto_quota_size = safe_add_offset(
            getSize() + disk_free_bytes, static_cast<int64_t>(m_quota_headroom.load(std::memory_order_relaxed)), nullptr);
        uint64_t quota_size = getQuotaSize();

        // пользователь установил размер квоты явным образом ?
        if (quota_size == 0)
            // нет... используем вычисленное значениа
            quota_size = auto_quota_size;

        bool start_autodelete = false;

        if ((getSize() + delta) > quota_size)
        {
            _somiVLOG_INFO(
                "Autodeleting started at size (%" PRIu64 " + %" PRIu64 ") > [%" PRIu64 "]...", getSize(), delta, quota_size);
            start_autodelete = true;
        }

        unsigned long quota_studies = m_quota_studies.load(std::memory_order_relaxed);
        if (quota_studies && getNumStudies() > quota_studies)
        {
            _somiVLOG_INFO("Autodeleting started number of studies (%lu) > [%lu]...", getNumStudies(), quota_studies);
            start_autodelete = true;
        }

        if (start_autodelete)
        {
            uint64_t auto_delete_started = getUpTimeSeconds();

            while (!cancelled() && ((getSize() + delta) > quota_size || (quota_studies && (getNumStudies() > quota_studies))))
            {
                if ((getUpTimeSeconds() - auto_delete_started) > 10)
                {
                    _somiLOG_INFO("Auto delete took too long time, put it on pause, will continue a bit later");
                    break;
                }

                if (!unlinkOldest(NULL,
                        false,
                        10,
                        [this, delta, quota_size, quota_studies]() -> bool
                        {
                            return !cancelled()
                                && ((getSize() + delta) > quota_size || (quota_studies && (getNumStudies() > quota_studies)));
                        }))
                {
                    _somiLOG_DEBUG("No studies available for auto-deletion, will try later");
                    m_overfilled = true;
                    break;
                }
                _somiVLOG_DEBUG("Storage size %" PRIu64, getSize());
            }
            _somiVLOG_INFO("Autodeleting finished at size (%" PRIu64 ") num (%lu)", getSize(), getNumStudies());
        }
        else
            m_overfilled = false;
    }
}

bool SomiStorageLocal::removeObsoleteStudies()
{
    if (!m_opened)
        return false;

    if (m_study_max_live_time || typeOf() == StorageType::vna)
    {
        // TODO: can take a long time need to add time limit
        if (unlinkOldest(NULL, true, 10, nullptr))
        {
            return true;
        }
    }

    return false;
}

bool SomiStorageLocal::removeObsoleteOrders()
{
    if (!m_opened)
        return false;

    if (m_order_max_live_time)
    {
        std::list<std::string> uids;

        if (!m_db->getOldestWorkitem(m_order_max_live_time, uids, 50))
        {
            _somiLOG_ERR("Failed to get the storage oldest workitem");
            return false;
        }

        somi::net::DicomSession session;
        for (const auto& w : uids)
        {
            deleteUPS(session, w);
        }

        if (uids.size())
            return true;
    }

    return false;
}

bool SomiStorageLocal::createStudyDbRecord(std::string studyUid)
{
    if (!m_db)
        return false;

    updateNumWriteRequests(1);

    // prepare variable for local instance of the study
    SomiStorageStudyLocal study(studyUid, getAES()->get_aeDefaultSupportedCharacterSet());
    chainLog(&study);

    SomiStorageItemLocker locker;
    SomiStorageStudy* studyPtr = getStudy(studyUid, false);
    if (studyPtr)
    {
        locker.setLock(studyPtr, false, false, true);
    }
    else
    {
        std::string datasetPath = calcStudyDatasetPath(studyUid);
        std::string metadataPath = calcStudyMetadataPath(studyUid);

        if (!study.open(datasetPath, metadataPath, false, false))
        {
            // todo: print something really sad :)
            return false;
        }
        studyPtr = &study;
        m_db->addStudy(*study.getIndex());
    }

    std::vector<somi::storage::ObjectInfo> images;

    std::list<SomiStorageRouteParams> plist;

    if (studyPtr->getRoutingInfo(plist))
    {
        m_db->updateStudyRoute(*studyPtr->getIndex(), studyPtr->getRouteStatus(), plist);
    }

    studyPtr->getListOfImages(images);
    _somiVLOG_WARN(
        "Register study %s (%u objects) in database", studyPtr->getUID().c_str(), static_cast<unsigned int>(images.size()));

    [[maybe_unused]] int object_counter = 0;

    for (const auto& v : images)
    {
        std::unique_ptr<SomiStorageImage> image = studyPtr->allocImage(true, v.uid, true);
        if (image)
        {
            uint64_t dicom_fileSize, dsi_fileSize;
            if (!somi::fsutil::getFileSize(image->getPathDicom(), &dicom_fileSize))
            {
                dicom_fileSize = 0;
            }
            if (!somi::fsutil::getFileSize(image->getPathDSI(), &dsi_fileSize))
            {
                dsi_fileSize = 0;
            }
            m_db->addObject(*image->getDSI(), static_cast<int64_t>(dicom_fileSize), static_cast<int64_t>(dsi_fileSize));
            object_counter++;
        }
        else
        {
            _somiVLOG_ERR("sic! invalid image entry %s", v.uid.c_str());
        }
    }
    return true;
}

OFCondition SomiStorageLocal::addHL7Message(
    const std::string& uid, const somi::net::HL7Session& session, const somi::hl7::Message& msg)
{
    OFCondition cond = SomiStorageDisk::addHL7Message(uid, session, msg);
    if (cond.bad())
        return cond;

    try
    {
        if (m_db)
        {
            const int insertedId = 0;  // m_db->insertHL7Message(getName(), msg.getId(), dateTime, sUid, msg);
            // cppcheck-suppress knownConditionTrueFalse
            if (insertedId >= 0)
            {
                _somiVLOG_INFO("Successfully inserted HL7 message with recid:  %x", static_cast<int>(insertedId));
            }
            else
            {
                _somiLOG_ERR("Failed to insert HL7 message");
                return EC_IllegalCall;
            }
        }
    }
    catch (const std::exception& e)
    {
        _somiVLOG_ERR("An error occurred: %s", e.what());
        return EC_InternalError;
    }

    return EC_Normal;
}

OFCondition SomiStorageLocal::updateHL7Message(const std::string& uid, const somi::hl7::Message& msg)
{
    try
    {
        if (m_db)
        {
            // change data in DB
            const bool updatedDB = true;  // m_db->updateHL7messageByUid(strUpdateDate, sUid, sMessage);
            if (!updatedDB)
            {
                _somiLOG_ERR("Error saving hl7 to the database");
                return EC_InternalError;
            }
        }
        else {}
    }
    catch (const std::exception& e)
    {
        _somiVLOG_ERR("An error occurred: %s", e.what());
        return EC_InternalError;
    }
    return SomiStorageDisk::updateHL7Message(uid, msg);
}

OFCondition SomiStorageLocal::deleteHL7Message(const std::string& uid)
{
    try
    {
        if (m_db)
        {
            const bool wasDeletedHl7msg = true;  // m_db->deleteHL7messageByUid(messageUid);
            if (!wasDeletedHl7msg)
            {
                _somiVLOG_ERR("Failed delete hl7 message file from database %s", uid.c_str());
                return EC_InternalError;
            }
        }
    }
    catch (const std::exception& e)
    {
        _somiVLOG_ERR("An error occurred: %s", e.what());
        return EC_InternalError;
    }

    return SomiStorageDisk::deleteHL7Message(uid);
}

bool SomiStorageLocal::updateStudyDbRecord(SomiStorageStudy& study, const somi::dsi::node* prev_index)
{
    if (study.getIndex())
    {
        if (m_db)
        {
            m_db->updateStudy(*study.getIndex(), prev_index);
        }
    }
    else
    {
        _somiLOG_ERR("No index can't update study db record!");
        return false;
    }

    return true;
}

bool SomiStorageLocal::updateStudyDbRouteInfo(
    SomiStorageStudy& study, const std::string& route_uid, [[maybe_unused]] const char* reason)
{
    if (study.getIndex())
    {
        std::list<SomiStorageRouteParams> all_routes_params;
        if (route_uid.length())
        {
            SomiStorageRouteParams params(route_uid, "route");

            if (study.getRoutingInfo(route_uid, params))
            {
                all_routes_params.push_back(params);
            }
        }
        else
        {
            study.getRoutingInfo(all_routes_params);
        }

        if (m_db && all_routes_params.size())
        {
            m_db->updateStudyRoute(*study.getIndex(), study.getRouteStatus(), all_routes_params);
            return true;
        }
    }
    else
    {
        _somiLOG_ERR("No index can't update study db record!");
    }

    return false;
}

OFCondition SomiStorageLocal::newObject(const somi::net::DicomSession& session,
    std::unique_ptr<somi::data::object> dataset,
    const somi::list& data_params,
    bool* isNewImage,
    bool* isNewStudy,
    std::string* objStudyUID,
    std::string* objDescription)
{
    OFCondition cond;
    bool new_study = false, new_image = false, filterApplied = false;
    std::string studyUID, instanceUID, sopClassUID, studyAccNUM;
    std::list<somi::automation::DelayedParams> delay_params;

    updateNumWriteRequests(1);

    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(session.cid()));

    // проверяем основные параметры метода
    if (dataset == nullptr || dataset->getDff() == nullptr)
        return EC_IllegalParameter;

    DcmDataset* dset = dataset->getDset();
    if (dset == nullptr)
        return EC_IllegalParameter;

    if (!canStore())
    {
        const char *_studyUID = NULL, *_instanceUID = NULL, *_sopClassUID = NULL;

        dset->findAndGetString(DCM_StudyInstanceUID, _studyUID);
        dset->findAndGetString(DCM_SOPInstanceUID, _instanceUID);
        dset->findAndGetString(DCM_SOPClassUID, _sopClassUID);
        _somiVLLOG_WARN(cid_log,
            "overfilled, can't store incoming image '%s:%s:%s'",
            _studyUID ? _studyUID : "U",
            _instanceUID ? _instanceUID : "U",
            _sopClassUID ? _sopClassUID : "U");
        return EC_IllegalCall;
    }

    {
        const char *_studyUID = NULL, *_instanceUID = NULL, *_sopClassUID = NULL;
        dset->findAndGetString(DCM_StudyInstanceUID, _studyUID);
        dset->findAndGetString(DCM_SOPInstanceUID, _instanceUID);
        dset->findAndGetString(DCM_SOPClassUID, _sopClassUID);
        E_TransferSyntax _xfer = dset->getOriginalXfer();
        DcmXfer _xf(_xfer);
        OFStringView _xfer_name = _xf.getXferName();
        if (_xfer_name.empty())
            _xfer_name = "U";
        _somiVLLOG_WARN(cid_log,
            "Incoming image %s:%.*s study %s, uid %s, sop %s, from %s to %s",
            "DATASET",
            SOMI_FMT_SV(_xfer_name),
            _studyUID ? _studyUID : "U",
            _instanceUID ? _instanceUID : "U",
            _sopClassUID ? _sopClassUID : "U",
            session.callingAddress().toString().c_str(),
            session.calledAddress().toString().c_str());
    }

    // вызов сценариев автоматизации на событие нового документа
    {
        uint64_t startFilterTime = getTimeMilliseconds();

        std::string _before_instance_uid = dataset->getInstanceUid();

        cond = getAutomationManager()->eventInDicomStorageObject(m_name, dataset, filterApplied, this);
        uint64_t endFilterTime = getTimeMilliseconds();
        if (cond.bad())
        {
            _somiVLLOG_ERR(cid_log,
                "Instance %s transformation failed: %s, time: %" PRIu64 " ms",
                _before_instance_uid.c_str(),
                cond.text(),
                endFilterTime - startFilterTime);
            return cond;
        }

        _somiVLLOG_INFO(cid_log,
            "Instance %s transformation time: %" PRIu64 " ms",
            _before_instance_uid.c_str(),
            endFilterTime - startFilterTime);

        if (dataset == nullptr || dataset->getDff() == nullptr)
        {
            _somiVLLOG_WARN(
                cid_log, "Instance %s is rejected by automation scenario (removed from context)", _before_instance_uid.c_str());
            return EC_Normal;
        }

        if (dataset->rejected())
        {
            _somiVLLOG_WARN(cid_log, "Instance %s is rejected by automation scenario", _before_instance_uid.c_str());
            return EC_Normal;
        }

        // перечитываем кэшированный ранее указатель на DcmDataset
        dset = dataset->getDset();
    }

    // read study attributes
    if (dset->findAndGetOFString(DCM_StudyInstanceUID, studyUID).bad() || studyUID.empty())
    {
        _somiLLOG_ERR(cid_log, "Wrong study UID");
        return EC_IllegalCall;
    }

    if (dset->findAndGetOFString(DCM_SOPInstanceUID, instanceUID).bad() || instanceUID.empty())
    {
        _somiLLOG_ERR(cid_log, "Wrong instance UID");
        return EC_IllegalCall;
    }
    if (dset->findAndGetOFString(DCM_SOPClassUID, sopClassUID).bad() || sopClassUID.empty())
    {
        _somiLLOG_ERR(cid_log, "Wrong SOP Class UID");
        return EC_IllegalCall;
    }
    if (dset->findAndGetOFString(DCM_AccessionNumber, studyAccNUM).bad())
    {
        studyAccNUM = "";
    }

    bool updateStudyDB = false, duplicate_study = false;
    SomiStorageStudyLocal* study;

    switch (getOrCreateStudy(session, &study, studyUID, true, dataset->getDff(), data_params))
    {
        case gesFailed:
            _somiVLLOG_ERR(cid_log, "Cannot find/create study %s!", studyUID.c_str());
            return EC_InvalidValue;
        case gesCreated:
            new_study = true;
            break;
        case gesFoundUpdated:
            updateStudyDB = true;
            [[fallthrough]];
        case gesFound:
            if (study->isComplete())
            {
                // okay, study is completed, now we have to decide what to do, remove study or just try to follow routing rules
                if (m_overwriteStudies)
                {
                    // settings tells us to overwrite routed study
                    if (study->isRouted() /* && study->hasObject(instanceUID)*/)
                    {
                        // overwrite study!
                        std::string details = study->getStudyDetails();
                        if (unlinkStudy(study))
                        {
                            _somiVLLOG_WARN(cid_log,
                                "Overwrite COMPLETE study %s [%s] by duplicate image %s!",
                                studyUID.c_str(),
                                details.c_str(),
                                instanceUID.c_str());
                            if (getOrCreateStudy(session, &study, studyUID, true, dataset->getDff(), data_params) == gesFailed)
                            {
                                _somiVLLOG_ERR(cid_log, "Cannot find/create study %s!", studyUID.c_str());
                                return EC_InvalidValue;
                            }
                            new_study = true;
                        }
                    }
                }
                else
                {
                    study->resetComplete();
                }
                // okay, ANY new or duplicated image for completed study will produce "duplicated study" event
                duplicate_study = true;
            }
            break;
    }

    if (isNewImage)
        *isNewImage = false;

    if (isNewStudy)
        *isNewStudy = new_study;

    if (objStudyUID && studyUID.length())
    {
        *objStudyUID = studyUID;
    }

    SomiStorageItemLocker lock(study, new_study, true, true);

    if (objDescription)
    {
        DcmXfer xfer(dset->getOriginalXfer());
        *objDescription = study->getStudyDetails() + ", [" + std::string(xfer.getXferName()) + "]";
    }

    if (!study->hasObject(instanceUID))
    {
        new_image = true;
    }

    if (isNewImage)
        *isNewImage = new_image;

    if (isNewStudy)
        *isNewStudy = new_study;

    bool duplicated_image = false;

    if (!new_image)
    {
        if (!m_overwriteImages)
        {
            _somiVLLOG_WARN(
                cid_log, "Skip duplicate image %s, study %s:%s", instanceUID.c_str(), m_name.c_str(), studyUID.c_str());
            return EC_Normal;
        }
        else
        {
            _somiVLLOG_WARN(
                cid_log, "Overwrite duplicate image %s, study %s:%s", instanceUID.c_str(), m_name.c_str(), studyUID.c_str());
        }

        cond = replaceImage(true, session, study, instanceUID, "", dataset->getDff(), data_params);

        if (cond.bad())
        {
            _somiVLLOG_WARN(cid_log,
                "Failed to replace duplicate image %s, study %s [%s]",
                instanceUID.c_str(),
                studyUID.c_str(),
                cond.text());
            return cond;
        }
        duplicated_image = true;
    }

    if (new_study)
    {
        //        if (data_delay_time)
        //            study->setDataDelay(data_delay_time);
    }

    if (delay_params.size())
    {
        study->addImageFilterDelayParams(instanceUID, delay_params);
    }

    somi::dsi::node image_dsi;
    uint64_t image_size = 0, dsi_size = 0;

    if (!duplicated_image
        && !study->addImage(
            session, nullptr, sopClassUID, instanceUID, dataset->getDff(), data_params, &image_dsi, &image_size, &dsi_size))
    {
        return EC_InvalidValue;
    }

    if (new_study)
    {
        if (!data_params.IsEmpty())
        {
            getAccessLogger()->OnStudyRecv(session, getName(), study->getUID(), study->getStudyDetails());
        }
    }

    if (new_image)
    {
        m_db->addObject(image_dsi, static_cast<int64_t>(image_size), static_cast<int64_t>(dsi_size));
    }

    if (new_image || duplicated_image)
    {
        somi::data::object mo(*dataset);
        mo.setNetworkParams(session);
        study->buildRoutePaths(duplicate_study, duplicated_image, mo, false);
        study->routeStudy(/*true*/);
    }

    changeSizes(new_study ? 1 : 0, new_image ? 1 : 0, 0, static_cast<int64_t>(image_size + dsi_size));

    askToCheckStorageSize(0 /*image_size + dsi_size*/);

    if (updateStudyDB)
    {
        // m_db->update...
    }

    if (!data_params.IsEmpty())
    {
        DcmXfer xfer(dset->getOriginalXfer());

        DIC_US mo_id = static_cast<DIC_US>(data_params.Findi("mo_id"));
        if (mo_id && instanceUID.length())
        {
            getProxyRequestManager()->notifyMoveRequest(
                mo_id, session, sopClassUID, std::string(xfer.getXferID()), instanceUID, study->pathObject(instanceUID), false);
        }

        getStatKeyManager()->analyze(
            new_image ? somi::action::eventInDicomStorageObject : somi::action::eventInDicomStorageDupObject, *dataset);

        if (new_study)
        {
            getStatKeyManager()->analyze(
                duplicate_study ? somi::action::eventInDicomStorageDupStudy : somi::action::eventInDicomStorageStudy, *dataset);

            if (getIPCMessenger())
                getIPCMessenger()->notifyNewStudy(session, studyUID, m_name, &(*dataset));

            getPriorManager()->fetch("", *dataset);
        }
        else
        {
            if (duplicate_study)
            {
                getStatKeyManager()->analyze(somi::action::eventInDicomStorageDupStudy, *dataset);

                if (getIPCMessenger())
                    getIPCMessenger()->notifyDuplicateStudy(session, studyUID, m_name, &(*dataset));
            }
        }

        if (new_image || duplicated_image)
        {
            somi::dicom::Utils::DE_ObjectRecType otype = somi::dicom::Utils::sopClassToRecordType(sopClassUID);

            if (otype == somi::dicom::Utils::ORT_SRDocument)
            {
                getIPCMessenger()->notifyNewSR(session, studyUID, instanceUID, m_name, &(*dataset));
            }
        }
    }

    if (new_study)
    {
        getDataProcessor()->taskRemoveFromWorklist(m_name, studyUID, studyAccNUM);
    }

    return EC_Normal;
}

#define BAD_DCM_FILES_STORAGE_MAX_SIZE MBYTES(50)

bool SomiStorageLocal::saveBadFileForSupportTeam(const std::string& filename, DcmDataset* imageDataSet)
{
    std::vector<std::string> list;

    uint64_t size = 0;
    std::string badFilesPath = m_path + "badfiles";
    std::string badFilesPaths = badFilesPath + std::filesystem::path::preferred_separator;

    if (!somi::fsutil::pathExists(badFilesPath))
    {
        somi::fsutil::makeDirectory(badFilesPaths);
    }
    somi::fsutil::readDirectory(badFilesPaths, list);

    for (const auto& name : list)
    {
        uint64_t fileSize;
        if (somi::fsutil::getFileSize((badFilesPaths + name), &fileSize))
        {
            size += fileSize;
        }
    }

    std::string badFileName = badFilesPaths + somi::fsutil::getTempFileName("");

    if (!filename.empty())
    {
        _somiVLOG_WARN("Support folder size %" PRIu64 ", file source %s, file destination %s",
            size,
            filename.c_str(),
            badFileName.c_str());
    }
    else
    {
        _somiVLOG_WARN("Support folder size %" PRIu64 ", data set source, file destination %s", size, badFileName.c_str());
    }
    if (size < BAD_DCM_FILES_STORAGE_MAX_SIZE && !somi::fsutil::pathExists(badFileName))
    {
        if (!filename.empty() && somi::fsutil::pathExists(filename))
        {
            return somi::fsutil::copyFile(filename, badFileName, true, true);
        }

        if (imageDataSet)
        {
            return imageDataSet->saveFile(badFileName, imageDataSet->getOriginalXfer(), EET_ExplicitLength) == EC_Normal;
        }
    }

    return false;
}

unsigned long SomiStorageLocal::getQuotaNumStudies() const
{
    return m_quota_studies.load(std::memory_order_relaxed);
}

void SomiStorageLocal::setQuotaNumStudies(unsigned long num)
{
    m_quota_studies.store(num, std::memory_order_relaxed);
    if (m_opened)
        askToCheckStorageSize(0);
}

unsigned int SomiStorageLocal::getOrderMaxLiveTime() const
{
    return m_order_max_live_time.load(std::memory_order_relaxed);
}

void SomiStorageLocal::setOrderMaxLiveTime(unsigned int value)
{
    unsigned int prev_time = m_order_max_live_time.load(std::memory_order_relaxed);
    if (prev_time != value)
    {
        m_order_max_live_time.store(value, std::memory_order_relaxed);

        if (m_order_max_live_time)
        {
            if (!prev_time || prev_time > m_order_max_live_time)
                askToRemoveObsoleteOrders();
        }
    }
}

unsigned int SomiStorageLocal::getStudyMaxLiveTime() const
{
    return m_study_max_live_time.load(std::memory_order_relaxed);
}

void SomiStorageLocal::setStudyMaxLiveTime(unsigned int value)
{
    unsigned int prev_time = m_study_max_live_time.load(std::memory_order_relaxed);
    if (prev_time != value)
    {
        m_study_max_live_time.store(value, std::memory_order_relaxed);

        if (m_study_max_live_time)
        {
            if (!prev_time || prev_time > m_study_max_live_time)
                askToRemoveObsoleteStudies();
        }
    }
}

unsigned int SomiStorageLocal::getHL7MaxLiveTime() const
{
    return m_hl7_max_live_time.load(std::memory_order_relaxed);
}

void SomiStorageLocal::setHL7MaxLiveTime(unsigned int value)
{
    unsigned int prev_time = m_hl7_max_live_time.load(std::memory_order_relaxed);
    if (prev_time != value)
    {
        m_hl7_max_live_time.store(value, std::memory_order_relaxed);

        if (m_hl7_max_live_time)
        {
            //            if (!prev_time || prev_time > m_hl7_max_live_time)
            //                askToRemoveObsoleteStudies();
        }
    }
}

bool SomiStorageLocal::getOverwriteImages() const
{
    return m_overwriteImages.load(std::memory_order_relaxed);
}

void SomiStorageLocal::setOverwriteImages(bool value)
{
    m_overwriteImages.store(value, std::memory_order_relaxed);
}

bool SomiStorageLocal::getOverwriteStudies() const
{
    return m_overwriteStudies.load(std::memory_order_relaxed);
}

void SomiStorageLocal::setOverwriteStudies(bool value)
{
    m_overwriteStudies.store(value, std::memory_order_relaxed);
}

void SomiStorageLocal::setQuotaSize(uint64_t value)
{
    auto prev_quota = m_quota_size.load(std::memory_order_relaxed);
    if (prev_quota != value)
    {
        m_quota_size.store(value, std::memory_order_relaxed);

        if (m_opened)
            askToCheckStorageSize(0);
    }
}

uint64_t SomiStorageLocal::getQuotaSize(void) const
{
    return m_quota_size.load(std::memory_order_relaxed);
}

uint64_t SomiStorageLocal::getQuotaHeadroomSize() const
{
    return m_quota_headroom.load(std::memory_order_relaxed);
}

void SomiStorageLocal::setQuotaHeadroomSize(uint64_t value)
{
    auto prev_quota = m_quota_headroom.load(std::memory_order_relaxed);
    if (prev_quota != value)
    {
        m_quota_headroom.store(value, std::memory_order_relaxed);

        if (m_opened)
            askToCheckStorageSize(0);
    }
}

void SomiStorageLocal::setLogStorage(SomiLogStorageInterface* log)
{
    SomiLogger::setLogStorage(log);
}

SomiStorageStudy* SomiStorageLocal::getStudy(const std::string& SOPInstanceUID, bool wrlock)
{
    if (!m_opened)
        return NULL;

    SomiStorageStudyLocal* study;

    return getStudy(&study, SOPInstanceUID, wrlock) > gesFailed ? study : NULL;
}

void SomiStorageLocal::getListOfStudies([[maybe_unused]] somi::list& list, [[maybe_unused]] bool onetoone)
{
    //    getList(list);
}

void SomiStorageLocal::getListOfOrders(somi::list& list, [[maybe_unused]] bool onetoone)
{
    std::string orders = getWorklistPath();

    std::vector<std::string> list2;

    somi::fsutil::readDirectory(orders, list2);

    std::string fext = ".dcm";

    for (const auto& fileName : list2)
    {
        if (fileName.rfind(fext) == (fileName.length() - 4))
        {
            list.Add(fileName, "", true);
        }
    }
}

void SomiStorageLocal::cancel()
{
    somi::parallel::worker::cancel();
    wakeup();
}

void SomiStorageLocal::compressStudies()
{
    if (typeOf() != StorageType::vna)
        return;

    std::string defaultCompression;

    if (getVNA())
    {
        defaultCompression = getVNA()->get_vnaDefaultCompressionMethod();
        if (!defaultCompression.length())
        {
            // VNA compression is disabled
            _somiLOG_WARN("VNA compression is disabled");
            return;
        }
        _somiVLOG_DEBUG("Set VNA compression to %s", defaultCompression.c_str());
    }

    std::list<std::string> uids;
    m_db->getUncompressedStudies(uids);

    if (uids.size())
    {
        _somiVLOG_WARN("Found %" SIZE_T_FMT "u not compressed studies", uids.size());

        auto it = uids.begin();

        while (it != uids.end())
        {
            std::string uid = (*it);

            getCompressor()->compressStudy(getName(), uid, defaultCompression);

            it++;
        }
    }
}

void SomiStorageLocal::routeUnfinishedStudies()
{
    std::list<std::string> uids;
    m_db->getUnfinishedStudyRoutes(getQueueManager()->getTimeToExpire(), uids);

    if (uids.size())
    {
        _somiVLOG_WARN("Found %" SIZE_T_FMT "u unfinished routes, lets push them to routing queue", uids.size());

        auto it = uids.begin();

        while (it != uids.end())
        {
            std::string uid = (*it);
            SomiStorageStudyLocal* study;

            if (tryGetStudy(uid, true, &study) == entSuccessful)
            {
                study->routeStudy();
                study->unlock(false);
                _somiVLOG_WARN("Study %s was (re)added to routing queue", uid.c_str());
            }
            it++;
        }
    }
}

void SomiStorageLocal::run()
{
    uint64_t last_compress_heap = 0, last_remove_obsolete = 0, last_compress_studies = 0, last_remove_obsolete_order = 0,
             last_check_storage_size = 0;
    uint64_t last_remove_obsolete_patient = 0;

    last_compress_heap = getUpTimeSeconds();

    routeUnfinishedStudies();

    volatile bool meta_flusher_cancelled = false;
    std::binary_semaphore meta_flusher_signal(0);

    std::thread meta_flusher(
        [&meta_flusher_signal, &meta_flusher_cancelled, this]
        {
            while (!meta_flusher_cancelled)
            {
                meta_flusher_signal.try_acquire_for(std::chrono::milliseconds(6000));
                if (!meta_flusher_cancelled)
                    flushMeta(10);
            }
        });

    while (!cancelled())
    {
        bool can_wait = true;
        if (m_run_study_migration && !cancelled())
        {
            if (!find_lost_studies(10))
            {
                std::string db_migration_config_name = "migrated_" + m_name;

                m_db->setConfigValue(db_migration_config_name, "yes");
                _somiLOG_WARN("Migration is complete");
                m_run_study_migration = false;

                std::unique_lock locker(m_mutexState);
                if (!strncmp(m_status_message.c_str(), "migrat", 6))
                {
                    m_status_message = "";
                }
            }
            else
            {
                can_wait = false;
            }
        }

        if (!m_run_study_migration && !cancelled())
        {
            if (m_run_order_migration)
            {
                if (!find_lost_workitems(100))
                {
                    std::string db_migration_config_name = "migratedorders_" + m_name;

                    m_db->setConfigValue(db_migration_config_name, "yes");
                    _somiLOG_WARN("Workitems migration is complete");
                    m_run_order_migration = false;

                    std::unique_lock locker(m_mutexState);
                    if (!strncmp(m_status_message.c_str(), "migrat", 6))
                    {
                        m_status_message = "";
                    }
                }
            }
        }

        if (can_wait)
        {
            wait();
        }
        uint64_t requestedSize = getRequestedStorageSize();

        if (!cancelled())
        {
            tryToManageRequestedStudies();
        }
        if (!cancelled() && (getUpTimeSeconds() - last_check_storage_size) >= STORAGE_CHECK_STORAGE_SIZE_TIME)
        {
#ifdef _DEBUG
            changeSizes(0, 0, 0, 0);
#endif
            checkStorageSize(requestedSize);
            last_check_storage_size = getUpTimeSeconds();
        }
        if (!cancelled())
        {
            // every 30 min we are trying to compact the memory heap
            if ((getUpTimeSeconds() - last_compress_heap) >= STORAGE_INDEX_COMPACT_HEAP_TIME)
            {
                _somiLOG_DEBUG("Heap defragmentation");
                unloadOldest(15);
                last_compress_heap = getUpTimeSeconds();
            }
        }
        if (!cancelled())
        {
            processIncomingImages();
        }
        if (!cancelled())
        {
            // every 60 mins we are trying to remove obsolete studies
            if (m_force_remove_obsolete_studies
                || (getUpTimeSeconds() - last_remove_obsolete) >= STORAGE_REMOVE_OBSOLETE_STUDIES_TIME)
            {
                //                _somiLOG_DEBUG("Remove obsolete studies");
                last_remove_obsolete = getUpTimeSeconds();
                m_force_remove_obsolete_studies = removeObsoleteStudies();
            }
        }
        if (!cancelled())
        {
            // every 4 hours we are trying to remove obsolete orders (worklist)
            if (m_force_remove_obsolete_orders
                || (getUpTimeSeconds() - last_remove_obsolete_order) >= STORAGE_REMOVE_OBSOLETE_ORDERS_TIME)
            {
                last_remove_obsolete_order = getUpTimeSeconds();
                if (!removeObsoleteOrders())
                {
                    m_force_remove_obsolete_orders = false;
                }
                else
                {
                    m_force_remove_obsolete_orders = true;
                }
            }
        }
        if (!cancelled())
        {
            if ((getUpTimeSeconds() - last_compress_studies) >= STORAGE_COMPRESS_STUDIES_TIME)
            {
                last_compress_studies = getUpTimeSeconds();
                compressStudies();
            }
        }
        if (!cancelled())
        {
            if ((getUpTimeSeconds() - last_remove_obsolete_patient) >= STORAGE_REMOVE_OBSOLETE_PATIENTS_TIME)
            {
                last_remove_obsolete_patient = getUpTimeSeconds();
                if (m_db)
                {
                    uint64_t estarttime = getTimeMilliseconds();
                    m_db->removeOldPatients();
                    _somiVLOG_INFO("removeOldPatientsHandler :: spent time %" PRIu64 " ms", getTimeMilliseconds() - estarttime);
                }
            }
        }
    }
    meta_flusher_cancelled = true;
    meta_flusher_signal.release();
    meta_flusher.join();
}

SomiStorageLocal::getStudyStatus SomiStorageLocal::getStudy(
    SomiStorageStudyLocal** entry, const std::string& SOPInstanceUID, bool wrlock, DcmFileFormat* dff)
{
    uint64_t startLock = getUpTimeMilliseconds();

    if (wrlock)
        updateNumWriteRequests(1);
    else
        updateNumReadRequests(1);

    if (entry)
        *entry = NULL;

    SomiStorageStudyLocal* study = nullptr;

    {
        std::shared_lock locker(m_mutexData);

        study = findStudy(SOPInstanceUID);

        if (!study)
            return gesFailed;

        int r = -1;

        if (wrlock)
        {
            r = study->wrlock();
        }
        else
            r = study->rdlock();

        if (r)
        {
            switch (r)
            {
                case -666:
                    _somiVLOG_ERR("Study %s already removed, can't lock it!", SOPInstanceUID.c_str());
                    break;
                default:
                    _somiVLOG_ERR("Can't lock study record %s: %d!", SOPInstanceUID.c_str(), r);
                    break;
            }
            return gesFailed;
        }
    }

    study->updateLastAccessTime();

    if (entry)
        *entry = study;

    // смотрим есть ли указание обновить свойства исследования
    if (wrlock && study->recreateFromNextObject())
    {
        // да, есть такое, проверяем является ли объект полноценным DICOM изображением
        DcmDataset* dset = dff ? dff->getDataset() : NULL;
        if (dset)
        {
            const char* sopClassUID = NULL;

            if (dset->findAndGetString(DCM_SOPClassUID, sopClassUID).good() && sopClassUID)
            {
                if (somi::dicom::Utils::sopClassToRecordType(sopClassUID) == somi::dicom::Utils::ORT_Image)
                {
                    // да, так и есть, обновляем свойства исследования в index.dsi используя этот объект
                    if (study->replaceDicomIndex(dff))
                    {
                        if (debugLevelVerbosity())
                        {
                            unsigned int deltaLock = static_cast<unsigned int>(getUpTimeMilliseconds() - startLock);
                            if (deltaLock > 3000)
                            {
                                _somiVLOG_DEBUG("Study %s opening/updating took %u ms!", SOPInstanceUID.c_str(), deltaLock);
                            }
                        }
                        return gesFoundUpdated;
                    }
                }
            }
        }
    }

    if (debugLevelVerbosity())
    {
        unsigned int deltaLock = static_cast<unsigned int>(getUpTimeMilliseconds() - startLock);
        if (deltaLock > 3000)
        {
            _somiVLOG_DEBUG("Study %s opening took %u ms!", SOPInstanceUID.c_str(), deltaLock);
        }
    }

    return gesFound;
}

SomiStorageLocal::getStudyStatus SomiStorageLocal::getOrCreateStudy(const somi::net::DicomSession& session,
    SomiStorageStudyLocal** entry,
    const std::string& SOPInstanceUID,
    bool wrlock,
    DcmFileFormat* dff,
    const somi::list& data_params)
{
    int r = -1;
    SomiStorageStudyLocal* study = nullptr;

    if (entry)
        *entry = NULL;

    uint64_t startLock = getUpTimeMilliseconds();

    // сначала предполагаем что исследование уже может быть в наличии
    // поэтому используем не монопольную блокировку списка загруженных исследований
    {
        std::shared_lock locker(m_mutexData);

        study = findStudy(SOPInstanceUID);
        if (study)
        {
            // исследование есть в списке, пытаемся заблокировать его с необходимым уровнем доступа
            if (wrlock)
            {
                r = study->wrlock();
                if (r == -666)
                {
                    // похоже что кто-то успел удалить исследование пока мы ждали его блокировки
                    // в данном случае вызывающий попросил создавать исследование поэтому делаем вид что его не было
                    // следующий вызов findStudy гарантирует отсуствие этой записи
                    r = 0;
                    study = nullptr;
                }
            }
            else
                r = study->rdlock();

            if (r)
            {
                _somiVLOG_ERR("Can't lock study record %s: %d!", SOPInstanceUID.c_str(), r);
                return gesFailed;
            }
        }
    }

    if (!study)
    {
        // блокируем список монопольно
        std::unique_lock locker(m_mutexData);

        // делаем перепроверку, это разумная плата за снижение издержек на полной блокировке очень важного и часто
        // используемого ресурса
        study = findStudy(SOPInstanceUID);
        // cppcheck-cuppress nullPointerRedundantCheck
        if (!study)
        {
            study = new SomiStorageStudyLocal(SOPInstanceUID, getAES()->get_aeDefaultSupportedCharacterSet());
            if (!study)
            {
                _somiVLOG_ERR("Can't allocate new study record '%s'", SOPInstanceUID.c_str());
                return gesFailed;
            }

            study->setStorage(this);
            chainLog(study);

            // new study can be only write locked
            r = study->wrlock();

            if (r)
            {
                _somiVLOG_ERR("Can't lock study record %s: %d!", SOPInstanceUID.c_str(), r);
                return gesFailed;
            }

            if (!study->create(
                    session, calcStudyDatasetPath(SOPInstanceUID), calcStudyMetadataPath(SOPInstanceUID), dff, data_params))
            {
                delete study;
                return gesFailed;
            }

            study->updateLastAccessTime();
            m_active_studies[SOPInstanceUID] = study;
            _somiVLOG_INFO("Added new study %s", SOPInstanceUID.c_str());

            if (entry)
                *entry = study;

            if (debugLevelVerbosity())
            {
                unsigned int deltaLock = static_cast<unsigned int>(getUpTimeMilliseconds() - startLock);
                if (deltaLock > 3000)
                {
                    _somiVLOG_DEBUG("Study %s creating took %u ms!", SOPInstanceUID.c_str(), deltaLock);
                }
            }
            return gesCreated;
        }
        else
        {
            // исследование успели создать, ждём его блокировки
            if (wrlock)
            {
                r = study->wrlock();
                // тут опять же есть тонкий момент что могут успеть снова удалить...
            }
            else
                r = study->rdlock();

            if (r)
            {
                _somiVLOG_ERR("Can't lock study record %s: %d!", SOPInstanceUID.c_str(), r);
                return gesFailed;
            }
        }
    }

    study->updateLastAccessTime();

    if (entry)
        *entry = study;

    // смотрим есть ли указание обновить свойства исследования
    if (wrlock && study->recreateFromNextObject())
    {
        // да, есть такое, проверяем является ли объект полноценным DICOM изображением
        DcmDataset* dset = dff ? dff->getDataset() : NULL;
        if (dset)
        {
            const char* sopClassUID = NULL;

            if (dset->findAndGetString(DCM_SOPClassUID, sopClassUID).good() && sopClassUID)
            {
                if (somi::dicom::Utils::sopClassToRecordType(sopClassUID) == somi::dicom::Utils::ORT_Image)
                {
                    // да, так и есть, обновляем свойства исследования в index.dsi используя этот объект
                    if (study->replaceDicomIndex(dff))
                    {
                        if (debugLevelVerbosity())
                        {
                            unsigned int deltaLock = static_cast<unsigned int>(getUpTimeMilliseconds() - startLock);
                            if (deltaLock > 3000)
                            {
                                _somiVLOG_DEBUG("Study %s opening/updating took %u ms!", SOPInstanceUID.c_str(), deltaLock);
                            }
                        }
                        return gesFoundUpdated;
                    }
                }
            }
        }
    }

    if (debugLevelVerbosity())
    {
        unsigned int deltaLock = static_cast<unsigned int>(getUpTimeMilliseconds() - startLock);
        if (deltaLock > 3000)
        {
            _somiVLOG_DEBUG("Study %s opening took %u ms!", SOPInstanceUID.c_str(), deltaLock);
        }
    }

    return gesFound;
}

SomiStorageLocal::deletionStatus SomiStorageLocal::tryRemoveStudy(const std::string& SOPInstanceUID)
{
    SomiStorageStudyLocal* study = NULL;

    switch (tryGetStudy(SOPInstanceUID, true, &study))
    {
        case entUnknown:
            // remove study from database
            unlinkStudy(NULL, &SOPInstanceUID);
            return delUnknown;
        case entBusy:
            return delBusy;
        default:
            break;
    }

    return unlinkStudy(study) ? delSuccessful : delFailed;
}

// study should be wrlocked
bool SomiStorageLocal::unlinkStudy(SomiStorageStudyLocal* study, const std::string* uid)
{
    unsigned int count = 0;
    uint64_t studySize = 0;
    bool size_available = false;

    std::string studyUid = study ? study->getUID() : (uid ? *uid : "");

    if (studyUid.length() == 0)
    {
        if (study)
            study->unlock(false);
        return false;
    }

    // unlink study files from disk storage
    _somiVLOG_INFO("Deleting study '%s'", studyUid.c_str());

    if (study)
        study->unlink(&count, &studySize);

    uint64_t num_objects = 0;
    uint64_t dicom_size = 0, other_size = 0;

    if (m_db->getStudySize(studyUid, num_objects, dicom_size, other_size))
    {
        size_available = true;
    }

    m_db->removeStudy(studyUid);

    if (size_available)
    {
        changeSizes(-1, -static_cast<long>(num_objects), 0, -static_cast<int64_t>(dicom_size + other_size));
    }
    else
    {
        changeSizes(-1, -static_cast<long>(count), 0, -static_cast<int64_t>(studySize));
    }

    if (study)
    {
        study->removeStorageItem();
        study->unlock(false);
    }

    //    _somiVLOG_DEBUG("Check hash and collection. (%d : %d) studies", m_items->GetCount(), m_hash.size());

    return true;
}

SomiStorageLocal::entryStatus SomiStorageLocal::tryGetStudy(
    const std::string& SOPInstanceUID, bool wrlock, SomiStorageStudyLocal** study)
{
    std::unique_lock locker(m_mutexData);

    SomiStorageStudyLocal* ptr = findStudy(SOPInstanceUID);

    if (!ptr)
    {
        return entUnknown;
    }

    if (study)
    {
        *study = ptr;
    }

    int r = -1;

    if (wrlock)
        r = ptr->trywrlock();
    else
        r = ptr->tryrdlock();

    if (r)
    {
        _somiVLOG_DEBUG("Locking study %s failed, will try later", SOPInstanceUID.c_str());
        return entBusy;
    }

    ptr->updateLastAccessTime();

    return entSuccessful;
}

bool SomiStorageLocal::isStudyExists(const std::string& SOPInstanceUID)
{
    //    std::unique_lock locker(m_mutex);

    _somiVLOG_DEBUG("Check if study %s exists", SOPInstanceUID.c_str());

    // mb better to use second alg.
    if (true)
    {
        if (m_db->isStudyExists(SOPInstanceUID))
            return true;
    }

    // our spare plan!
    if (!somi::fsutil::pathExists(calcStudyDatasetPath(SOPInstanceUID), 2)
        && !somi::fsutil::pathExists(calcStudyPathOld1(SOPInstanceUID), 2))
        return false;

    _somiVLOG_DEBUG("Study does not registered in database but exists on disk! %s", SOPInstanceUID.c_str());

    return true;
}

// search by ref fields and returns list of matched objects uids
bool SomiStorageLocal::cfind(const deDicomQuery& qp,
    [[maybe_unused]] DB_QUERY_CLASS root,
    DE_QUERY_LEVEL level,
    const somi::dsi::node& obj,
    std::list<std::pair<std::string, std::string>>& list,
    bool& sorted,
    bool& matched)
{
    matched = false;

    // set 'is sorted' flag to false
    sorted = false;

    switch (level)
    {
        case PATIENT_LEVEL:
        {
            if (!m_db->findPatient(qp, obj, list, sorted, matched))
                return false;
        }
        break;
        case STUDY_LEVEL:
        {
            if (!m_db->findStudy(qp, obj, list, sorted, matched))
                return false;
        }
        break;
        case SERIE_LEVEL:
        {
            if (!m_db->findSeries(qp, obj, list, sorted, matched))
                return false;
        }
        break;
        case IMAGE_LEVEL:
        {
            if (!m_db->findImage(qp, obj, list, sorted, matched))
                return false;
        }
        break;
        default:
            return false;
    }

    if (typeOf() == StorageType::vna)
    {
        // for big database we can't allow unsorted or unmatched output - thats too expensive to match against real objects in
        // C-Find handler (SomiDcmDb)
        if (!sorted)
        {
            _somiLOG_WARN("mark c-find database search result as \"sorted\", please check request fields!");
            sorted = true;
        }

        if (!matched)
        {
            _somiVLOG_WARN(
                "c-find request can not be fully mapped to vna database, partial match is disabled, dropping %zu records and return empty table",
                list.size());
            list.clear();
        }
    }

    return true;
}

bool SomiStorageLocal::cfind_worklist(const deDicomQuery& qp,
    const somi::dsi::node& obj,
    std::list<std::pair<std::string, std::string>>& result,
    bool& sorted,
    bool& matched)
{
    matched = false;

    // set 'is sorted' flag to false
    sorted = false;

    std::list<std::string> workitems;

    if (!m_db->findWorkitem(qp, obj, workitems, sorted, matched))
        return false;

    if (!sorted)
    {
        // enable partial pre-sorting for now
        //        _somiLOG_WARN("mark c-find database search result as \"sorted\", please check request fields!");
        //        sorted = true;
    }

    if (!matched)
    {
        // enable partial pre-matching for now
        //        _somiVLOG_WARN("c-find request can not be fully mapped to sql database, partial match is disabled, dropping %d
        //        records and return empty table", list.GetCount()); result.Clear();
    }

    for (const auto& i : workitems)
    {
        result.emplace_back(i, calcWorkitemPath(i, true) + i + ".dsi");
    }

    return true;
}

OFCondition SomiStorageLocal::createUPS(
    const somi::net::DicomSession& session, const std::string& SOPInstanceUID, const somi::dsi::node& obj)
{
    OFCondition cond = m_db->addWorkitem(SOPInstanceUID, obj);

    if (cond.bad())
        return cond;

    return SomiStorageDisk::createUPS(session, SOPInstanceUID, obj);
}

OFCondition SomiStorageLocal::updateUPS(
    const somi::net::DicomSession& session, const std::string& SOPInstanceUID, const somi::dsi::node& obj)
{
    OFCondition cond = m_db->updateWorkitem(SOPInstanceUID, obj);

    if (cond.bad())
        return cond;

    return SomiStorageDisk::updateUPS(session, SOPInstanceUID, obj);
}

OFCondition SomiStorageLocal::deleteUPS(const somi::net::DicomSession& session, const std::string& SOPInstanceUID)
{
    OFCondition cond = m_db->removeWorkitem(SOPInstanceUID);

    if (cond.bad())
        return cond;

    return SomiStorageDisk::deleteUPS(session, SOPInstanceUID);
}

bool SomiStorageLocal::removeImage(const std::string& studyUid, const std::string& imageUid)
{
    updateNumWriteRequests(1);

    SomiStorageStudy* study = getStudy(studyUid, true);

    if (study)
    {
        uint64_t image_size = 0, dsi_size = 0;

        if (study->removeImage(imageUid, &image_size, &dsi_size))
        {
            std::unique_ptr<SomiStorageImage> image_ = study->allocImage(true, imageUid, false);

            if (image_ && image_->getDSI())
            {
                m_db->removeObject(*image_->getDSI(), static_cast<int64_t>(image_size), static_cast<int64_t>(dsi_size));
            }
            changeSizes(0, -1, 0, -static_cast<int64_t>(image_size + dsi_size));

            return true;
        }
    }

    return false;
}

OFCondition SomiStorageLocal::replaceImage(bool register_duplicate,
    const somi::net::DicomSession& session,
    const std::string& studyUid,
    const std::string& imageUid,
    const std::string& fileName,
    DcmFileFormat* dff,
    const somi::list& data_params)
{
    SomiStorageStudy* study = getStudy(studyUid, true);

    if (!study)
    {
        _somiVLOG_ERR("Failed to lock study %s to replace image %s (%s)", studyUid.c_str(), imageUid.c_str(), fileName.c_str());
        return EC_IllegalCall;
    }
    SomiStorageItemLocker lock(study, false, true, true);

    return replaceImage(register_duplicate, session, study, imageUid, fileName, dff, data_params);
}

OFCondition SomiStorageLocal::replaceImage(bool register_duplicate,
    const somi::net::DicomSession& session,
    SomiStorageStudy* study,
    const std::string& imageUid,
    const std::string& fileName,
    DcmFileFormat* dff,
    const somi::list& data_params)
{
    if (!study)
        return EC_IllegalCall;

    uint64_t old_image_size = 0, old_dsi_size = 0, new_image_size = 0, new_dsi_size = 0;

    OFCondition cond = study->replaceImage(register_duplicate,
        session,
        imageUid,
        fileName,
        dff,
        data_params,
        &old_image_size,
        &old_dsi_size,
        &new_image_size,
        &new_dsi_size);

    if (cond.good())
    {
        int64_t delta_size
            = static_cast<int64_t>(new_image_size + new_dsi_size) - static_cast<int64_t>(old_image_size + old_dsi_size);

        std::unique_ptr<SomiStorageImage> image_ = study->allocImage(true, imageUid, false);

        if (image_ && image_->getDSI())
        {
            _somiVLOG_DEBUG("Replace, remove object %s, dicom size %" PRIu64 ", other size %" PRIu64,
                imageUid.c_str(),
                old_image_size,
                old_dsi_size);
            m_db->removeObject(*image_->getDSI(), static_cast<int64_t>(old_image_size), static_cast<int64_t>(old_dsi_size));
            _somiVLOG_DEBUG("Replace, add object %s, dicom size %" PRIu64 ", other size %" PRIu64,
                imageUid.c_str(),
                new_image_size,
                new_dsi_size);
            m_db->addObject(*image_->getDSI(), static_cast<int64_t>(new_image_size), static_cast<int64_t>(new_dsi_size));
        }
        else
        {
            _somiVLOG_DEBUG("Object %s db record is not replaced", imageUid.c_str());
        }
        changeSizes(0, 0, 0, delta_size);

        return EC_Normal;
    }

    return cond;
}

std::string SomiStorageLocal::findObjectStudy(std::string SOPInstanceUID)
{
    //    std::shared_lock locker(m_mutexData);

    if (!m_db)
        return "";

    return m_db->getImageStudy(SOPInstanceUID);
}

std::string SomiStorageLocal::findSeriesStudy(const std::string& SOPInstanceUID)
{
    //    std::shared_lock locker(m_mutexData);

    if (!m_db)
        return "";

    return m_db->getSeriesStudy(SOPInstanceUID);
}


void SomiStorageLocal::flushMeta(unsigned int max_sec_db_unflushed)
{
    uint64_t started = getUpTimeSeconds();

    // first, make list of suitable studies
    std::list<std::string> studies;
    {
        std::unique_lock locker(m_mutexData);

        studies_hash_map::iterator it;
        for (it = m_active_studies.begin(); it != m_active_studies.end();)
        {
            SomiStorageStudyLocal* study = (*it).second;

            ++it;

            uint64_t study_db_change_time = study->dbChangeTime();
            if (study_db_change_time && (started > study_db_change_time)
                && ((started - study_db_change_time) >= max_sec_db_unflushed))
            {
                if (!study->tryrdlock() && !study->isStorageItemRemoved())
                {
                    studies.push_back(study->getUID());
                    study->unlock(false);
                }
            }
        }
    }

    for (const auto& uid : studies)
    {
        // dirty cast but we can do it here
        SomiStorageStudyLocal* study = reinterpret_cast<SomiStorageStudyLocal*>(getStudy(uid, true));

        if (study)
        {
            // recheck may be it is already flushed
            uint64_t study_db_change_time = study->dbChangeTime();

            if (study_db_change_time && (started > study_db_change_time)
                && ((started - study_db_change_time) >= max_sec_db_unflushed))
            {
                // force meta data flushing
                study->unlock(true);
            }
            else
            {
                // do not force flushing
                study->unlock(false);
            }
        }
        else
        {
            // thats okay may be already removed
        }
    }
}

void SomiStorageLocal::unloadOldest([[maybe_unused]] int max_lag_sec)
{
    uint64_t started = getUpTimeSeconds();
    std::unique_lock locker(m_mutexData);

    studies_hash_map::iterator it;
    for (it = m_active_studies.begin(); it != m_active_studies.end();)
    {
        SomiStorageStudy* study = (*it).second;
        uint64_t study_access_time = 0;
        studies_hash_map::iterator its = it++;

        if (!study->tryrdlock())
        {
            study_access_time = study->getLastAccessTime();
            study->unlock(false);
        }

        if (study
            && (study->isStorageItemRemoved()
                || ((started > study_access_time) && (started - study_access_time) > STORAGE_VNA_UNLOAD_STUDY_FROM_CACHE_TIME)))
        {
            if (study->isStorageItemRemoved())
            {
                _somiVLOG_DEBUG("Unload REMOVED study %s from first level of the cache", study->getUID().c_str());
                m_active_studies.erase(its);
                delete study;
            }
            else
            {
                if (!study->trywrlock())
                {
                    _somiVLOG_DEBUG("Unload study %s from first level of the cache", study->getUID().c_str());
                    m_active_studies.erase(its);
                    study->unlock(true);
                    delete study;
                }
            }
        }
    }
}

// remove one (if unlinkedStudyUID is not NULL) or up to 10 studies allowed by
// storage "Study retention period" (for regular storages)
// or by "VNA Study retention period" (for VNA storages)
// onlyObsolete = true if this is periodic request and we don't have problem with disk size
bool SomiStorageLocal::unlinkOldest(
    std::string* unlinkedStudyUID, bool onlyObsolete, int nWindowWidth, somi::OptionalInvocableR<bool> auto&& approver)
{
    // hmm ?    std::unique_lock locker(m_mutex);

    std::list<unsigned int> list;

    if (typeOf() == StorageType::vna)
    {
        // VNA
#if 0
        // request retention rules for this storage
        getVNA()->getRetention(m_name, list);

        if (list.IsEmpty())
        {
            // no active rules for this VNA storage, add default record
            unsigned int intVNADefaultRP = getVNA()->get_vnaDefaultRetentionPeriod();
            if (intVNADefaultRP == 0)
            {
                // no default retention period ? it is very strange lets use 100 years
                intVNADefaultRP = 365 * 100;
                _somiVLOG_WARN("Storage is VNA but default retention period is not set, use %d days period", intVNADefaultRP);
            }
            list.Add(new deVnaRetentionRule(intVNADefaultRP, ""));
        }
#endif
        unsigned int intVNADefaultRP = getVNA()->get_vnaDefaultRetentionPeriod();

        if (intVNADefaultRP == 0)
        {
            // no default retention period ? it is very strange lets use 100 years
            intVNADefaultRP = 365 * 100;
            _somiVLOG_WARN("Storage is VNA but default retention period is not set, use %d days period", intVNADefaultRP);
        }
        list.push_back(intVNADefaultRP);
    }
    else
    {
        // regular storage

        if (onlyObsolete)
        {
            // remove routed studies using default rule "study retention period" (durability period) from the storage settings

            // for non VNA storages we can remove studies at the termination of the durability period
            unsigned int max_live_time
                = m_study_max_live_time > 0 ? (m_study_max_live_time + 60 * 60 * 24 - 1) / (60 * 60 * 24) : 0;

            // study retention period is Auto, exit
            if (!max_live_time)
                return false;

            // add virtual retention rule based on "study retention period"
            list.push_back(max_live_time);
        }
        else
        {
            // this is FIFO auto deletion for example if we need more space to receive new studies
            // for non VNA storages we can remove any suitable routed study
            list.push_back(0);
        }
    }

    bool bRemoveStopped = false;
    int nOffset = 0;
    int studies_removed = 0;
    do
    {
        std::list<std::string> uids;

        if (!m_db->getOldestStudy(list, uids, nWindowWidth, nOffset))
        {
            _somiLOG_ERR("Failed to get the storage oldest study");
            break;
        }

        if (uids.empty())
        {
            // nothing to delete
            break;
        }

        nOffset += nWindowWidth;

        // check if we can delete something
        auto it = uids.begin();
        while (it != uids.end())
        {
            // если доступен функтор подтверждения удаления вызываем его
            std::optional<bool> remove_approved = somi::tryInvokeResult(std::forward<decltype(approver)>(approver));
            if (remove_approved.has_value() && !remove_approved.value())
            {
                // удаление не подтверждено
                bRemoveStopped = true;
                _somiVLOG_DEBUG("The deletion of the oldest DICOM studies has been stopped (at %d)", studies_removed + 1);
                break;
            }

            std::string uid = (*it);
            SomiStorageStudyLocal* study = nullptr;
            switch (tryGetStudy(uid, true, &study))
            {
                case entUnknown:  // study is inaccessible, remove study from database
                    unlinkStudy(NULL, &uid);
                    break;
                case entBusy:  // locked, skip it
                    break;
                case entSuccessful:
                    if (study->isRouted() && !study->isOnHold())
                    {
                        if (unlinkStudy(study))
                        {
                            if (unlinkedStudyUID)
                            {
                                *unlinkedStudyUID = uid;
                                return true;
                            }
                            studies_removed++;
                        }
                    }
                    else
                    {
                        study->unlock(false);
                    }
                    break;
            }
            it++;
        }

    } while (!bRemoveStopped && (studies_removed < nWindowWidth));

    return (studies_removed > 0) ? true : false;
}

unsigned int SomiStorageLocal::getCount()
{
    //    std::unique_lock locker(m_mutex);

    //    return m_items->GetCount();
    return 0;
}

bool SomiStorageLocal::canStore() const
{
    return !m_overfilled;
}

SomiStorageStudyLocal* SomiStorageLocal::findStudy(const std::string& SOPInstanceUID)
{
    studies_hash_map::iterator it = m_active_studies.find(SOPInstanceUID);

    if (it != m_active_studies.end())
    {
        if ((*it).second->isStorageItemRemoved())
        {
            _somiVLOG_DEBUG("Unload REMOVED study %s from first level of the cache", (*it).second->getUID().c_str());
            delete (*it).second;
            m_active_studies.erase(SOPInstanceUID);
            return NULL;
        }
        return (*it).second;
    }

    if (!m_db->isStudyExists(SOPInstanceUID))
        return NULL;

    // no studies in first level cache, trying to load it from disk cache
    // first calculate and check hashed layout path
    std::string studyDatasetPath = calcStudyDatasetPath(SOPInstanceUID);
    std::string studyMetadataPath = calcStudyMetadataPath(SOPInstanceUID);
    if (!somi::fsutil::pathExists(studyDatasetPath, 2))
    {
        _somiVLOG_INFO("Trying to check study path '%s' using old storage schema", studyDatasetPath.c_str());
        // ok check old style folder path
        studyDatasetPath = calcStudyPathOld1(SOPInstanceUID);
    }

    SomiStorageStudyLocal* study = new SomiStorageStudyLocal(SOPInstanceUID, getAES()->get_aeDefaultSupportedCharacterSet());
    study->setStorage(this);
    chainLog(study);

    bool validate = false;

    if (!somi::fsutil::pathExists(studyDatasetPath, 2))
    {
        _somiVLOG_ERR("Study folder '%s' is lost", studyDatasetPath.c_str());
        delete study;
        return NULL;
    }

    if (!study->open(studyDatasetPath, studyMetadataPath, validate, validate))
    {
        _somiVLOG_ERR("Failed to open study '%s' from '%s'('%s')",
            SOPInstanceUID.c_str(),
            studyDatasetPath.c_str(),
            studyMetadataPath.c_str());
        delete study;
        return NULL;
    }

    m_active_studies[study->getUID()] = study;

    return study;
}

// compare two strings (empty strings are always regarded as unequal)
[[maybe_unused]] static bool compare(const std::string& string1, const std::string& string2)
{
    if (string1.empty() || string2.empty())
        return false;
    return (string1.compare(string2) == 0) ? true : false;
}

// study record

SomiStorageStudyLocal::SomiStorageStudyLocal(std::string uid, std::string def_charset) : SomiStorageStudyDisk(uid, def_charset)
{
    m_rwlock = new OFReadWriteLock();
    m_rwlocker = new OFReadWriteLocker(*m_rwlock);
    m_recreateFromNextObject = false;
}

SomiStorageStudyLocal::~SomiStorageStudyLocal()
{
    delete m_rwlocker;
    delete m_rwlock;
}

bool SomiStorageStudyLocal::create(const somi::net::DicomSession& session,
    const std::string& datasetPath,
    const std::string& metadataPath,
    DcmFileFormat* dff,
    const somi::list& data_params)
{
    std::string str;

    if (!SomiStorageStudyDisk::create(session, datasetPath, metadataPath, dff, data_params))
        return false;

    if (m_index->find(0x00080016, str))
    {
        m_recreateFromNextObject
            = str.length() == 0 || somi::dicom::Utils::sopClassToRecordType(str) != somi::dicom::Utils::ORT_Image;
    }

    return true;
}

bool SomiStorageStudyLocal::reindex()
{
    if (!SomiStorageStudyDisk::reindex())
        return false;

    somi::data::object mo(m_index.get());

    mo.setNetworkParams(somi::net::DicomSession(
        0, somi::net::Address(m_index->findString("caller"sv, "")), somi::net::Address(m_index->findString("callee"sv, ""))));

    buildRoutePaths(false, false, mo, true);

    return flushIndex();
}

bool SomiStorageStudyLocal::replaceDicomIndex(DcmFileFormat* dff)
{
    if (!SomiStorageStudyDisk::replaceDicomIndex(dff))
        return false;

    m_recreateFromNextObject = false;

    return true;
}

bool SomiStorageStudyLocal::addImageFilterDelayParams(
    const std::string& instanceUID, const std::list<somi::automation::DelayedParams>& params)
{
    if (!m_index)
        return false;

    if (isReadOnly())
    {
        _somiVLOG_ERR("can't update image %s delay params for read-only study %s", instanceUID.c_str(), m_uid.c_str());
        return false;
    }

    somi::dsi::node* delayedFilters = m_index->findSubStr("filter"sv);
    if (!delayedFilters)
    {
        delayedFilters = m_index->setMap("filter"sv, true, 16, 256, 256);
    }

    for (const auto& it : params)
    {
        if (it.filterName.length())
        {
            somi::dsi::node* eventParams = delayedFilters->findSubStr(it.filterName);
            if (!eventParams)
            {
                eventParams = delayedFilters->setMap(it.filterName, true, 16, 256, 256);

                eventParams->add("index"sv, it.filterId);
                eventParams->add("refuid"sv, it.filterRefUid);
                eventParams->add("action"sv, it.actionId);
                eventParams->add("delay"sv, it.delay);
                eventParams->add64("finished"sv, uint64_t{ 0 });
            }


            somi::dsi::node* filterObjects = eventParams->findSubStr("objects"sv);
            if (!filterObjects)
            {
                filterObjects = eventParams->setMap("objects"sv, true, 16, 1024, 256);
            }
            filterObjects->add64(instanceUID, uint64_t{ 0 });
        }
    }

    changeIndex();

    return true;
}

bool SomiStorageStudyLocal::applyDelayedFilter(const std::string& refuid)
{
    if (isReadOnly())
    {
        _somiVLOG_ERR("can't apply delayed filter (ref uid %s) in read-only study %s", refuid.c_str(), m_uid.c_str());
        return false;
    }

    std::string caller, callee;

    m_index->find("caller"sv, caller);
    m_index->find("callee"sv, callee);

    bool updateDbRecord = false;

    //	build update optimization tree
    somi::dsi::node fOptList, prevIndex;
    fOptList.create(0);

    somi::dsi::node* filterList = m_index->findSubStr("filter");
    if (!filterList)
    {
        _somiVLOG_WARN("No filters recorded to apply %s!", refuid.c_str());
        return false;
    }

    for (unsigned int i = 0; i < filterList->get_num_strs(); i++)
    {
#if 0
        const char* filterItemName = filterList->get_str_name(filterList->get_str(i));
        somi::dsi::node* filterItem = dsiStrItem2Object(filterList->get_str(i));

        if (filterItem)
        {
            time_t finished = filterItem->findi64("finished", 0, 8);
            if (!finished && filterItem->findString("refuid", "", 6) == refuid)
            {
                int fIndex = filterItem->findi("index", 0, 5);
                int fAction = filterItem->findi("action", 0, 6);
                deFilterEntry *fe = getFilterManager()->getRecord(fIndex, false);

                if (fe)
                {
                    deWrRdLocker lock(fe, false, true);
                    somi::dsi::node *filterObjects = filterItem->findSubStr("objects", 7);
                    if (filterObjects)
                    {
                        for (unsigned int j = 0; j < filterObjects->get_num_strs(); j++)
                        {
                            const char *objectUid = filterObjects->get_str_name(filterObjects->get_str(j));
                            int64_t applyTime = filterObjects->getInt64(filterObjects->get_str(j));

                            if (!applyTime)
                            {
                                somi::dsi::node *targetObject = fOptList.findSubStr(objectUid);
                                if (!targetObject)
                                {
                                    targetObject = fOptList.addSubItem(objectUid, true, true, 0);
                                }
                                somi::dsi::node *targetFilter = targetObject->findSubStr(filterItemName);
                                if (!targetFilter)
                                {
                                    targetFilter = targetObject->addSubItem(filterItemName, true, true, 0);
                                }
                                targetFilter->add("index", fIndex);
                                targetFilter->add("action", fAction);
                            }
                        }
                    }
                }
            }
        }
#endif
    }

    std::string indexInstanceUid = m_index->findString(0x00080018, "");

    // now iterate matched objects and apply filters
    for (unsigned int i = 0; i < fOptList.get_num_strs(); i++)
    {
        somi::dsi::str_item* obj_item = fOptList.get_str(i);
        const std::string objectUid{ fOptList.get_str_name(obj_item) };
        somi::dsi::node* objObj = itemToNode(obj_item);

        if (objObj)
        {
            _somiVLOG_INFO("Updating object %s", objectUid.c_str());

            std::unique_ptr<SomiStorageImage> image = allocImage(false, objectUid, false);

            if (image)
            {
                DcmFileFormat* dff = image->getDicom();
                if (dff)
                {
                    bool filterIsApplied = false;
                    somi::data::object mo(dff, getStorageName().c_str());

                    mo.setNetworkParams().callingAddress(somi::net::Address(caller));
                    mo.setNetworkParams().calledAddress(somi::net::Address(callee));

                    for (unsigned int j = 0; j < objObj->get_num_strs(); j++)
                    {
                        somi::dsi::str_item* filter_item = objObj->get_str(j);
                        const std::string filterName{ objObj->get_str_name(filter_item) };
                        somi::dsi::node* filterObj = itemToNode(filter_item);
                        if (filterObj)
                        {
#if 0
                            std::string action = filterObj->findString("action", 0, 6);
                            int index = filterObj->findi("index", 0, 5);

                            deFilterEntry *fe = getFilterManager()->getRecord(index, false);
                            if (fe)
                            {
                                deWrRdLocker lock(fe, false, true);

                                if (fe->execute(action, mo))
                                {
                                    filterIsApplied = true;
                                    if (indexInstanceUid == objectUid)
                                    {
                                        // also apply filter to index object if necessary
                                        if (!updateDbRecord)
                                            prevIndex = *m_index;

                                        somi::data::object moi(m_index, getStorageName().c_str());

                                        moi.setNetworkParams().callingAddress(caller);
                                        moi.setNetworkParams().calledAddress(callee);

                                        _somiVLOG_INFO("applying transformation to study %s index object", m_uid.c_str());

                                        if (fe->execute(action, moi))
                                        {
                                            // commit changes later
                                            changeIndex();
                                            updateDbRecord = true;
                                        }
                                    }
                                }
                            }
                            else
                            {
                                _somiVLOG_ERR("Failed to lock filter index %d action %s", index, action.c_str());
                            }
#endif
                        }
                        // mark this filter:object as applied, set apply time
                        somi::dsi::node* indFilterObj = filterList->findSubStr(filterName);
                        if (indFilterObj)
                        {
                            somi::dsi::node* indFilterObjs = indFilterObj->findSubStr("objects"sv);
                            if (indFilterObjs)
                            {
                                indFilterObjs->add64(objectUid, time(0));
                            }
                        }
                    }

                    if (filterIsApplied)
                    {
                        // at least one filter was applied, replace image
                        E_TransferSyntax xfer = dff->getDataset()->getOriginalXfer();

                        // store file either with meta header or as pure dataset
                        std::string tmpFileName = somi::fsutil::getTempFileName(getStorage()->getIncomingPath());

                        OFCondition cond = dff->saveFile(
                            tmpFileName.c_str(), xfer, EET_ExplicitLength, EGL_recalcGL, EPD_noChange, 0, 0, EWM_fileformat);
                        if (cond.good())
                        {
                            if (getStorage()
                                    ->replaceImage(false, somi::net::DicomSession(), this, objectUid, tmpFileName, dff, {})
                                    .bad())
                            {
                            }
                        }
                        else
                        {
                            _somiVLOG_ERR("cannot write DICOM file: %s: %s", tmpFileName.c_str(), cond.text());
                        }

                        if (tmpFileName.length() && somi::fsutil::pathExists(tmpFileName))
                        {
                            ::unlink(tmpFileName.c_str());
                        }
                    }
                }
                else
                {
                    _somiVLOG_ERR("Failed to allocate dicom object %s", objectUid.c_str());
                }
            }
            else
            {
                _somiVLOG_ERR("Failed to allocate dicom object %s", objectUid.c_str());
            }
        }
    }

    // finalize filters
    for (unsigned int i = 0; i < filterList->get_num_strs(); i++)
    {
        // TODO: unused filterItemName
        // const char *filterItemName = filterList->get_str_name(filterList->get_str(i));
        somi::dsi::node* filterItem = itemToNode(filterList->get_str(i));

        if (filterItem)
        {
            time_t finished = filterItem->findi64("finished"sv, 0);
            if (!finished && filterItem->findString("refuid"sv, "") == refuid)
            {
                filterItem->add64("finished"sv, time(0));
                changeIndex();
            }
        }
    }

    if (updateDbRecord)
    {
        changeIndex();

        getStorage()->updateStudyDbRecord(*this, &prevIndex);
    }
    else
        changeIndex();

    routeStudy();

    return true;
}

bool SomiStorageStudyLocal::closeRoutePath(const std::string& routeUid, const char* reason)
{
    if (isReadOnly())
    {
        _somiLOG_ERR("Can't close route path in read-only mode");
        return false;
    }

    somi::dsi::node* route_paths = m_index->findSubStr("route_paths");
    if (route_paths)
    {
        somi::dsi::node* route_path = route_paths->findSubStr(routeUid);
#if 1
        // workaround fixing ugly issue in dsi::move
        // iterate and close all duplicated records
        // TODO: remove this patch in a beautiful future!!!
        unsigned int rns = route_paths->get_num_strs();
        for (unsigned int i = 0; i < rns; i++)
        {
            somi::dsi::str_item* fins = route_paths->get_str(i);
            const std::string_view fins_name = route_paths->get_str_name(fins);
            if (routeUid == fins_name)
            {
                somi::dsi::node* route_path2 = itemToNode(fins);

                if (route_path2)
                {
                    if (!route_path)
                    {
                        route_path = route_path2;
                    }
                    route_path2->add64("finished"sv, time(0));
                    if (reason)
                        route_path2->add("reason"sv, reason);
                }
            }
        }
#endif
        if (route_path)
        {
            route_path->add64("finished"sv, time(0));
            if (reason)
                route_path->add("reason"sv, reason);

            if ((!reason || !strcmp(reason, "ok")) && !route_path->findi("analyzed"sv, 0))
            {
                route_path->add("analyzed"sv, 1);

                std::string study_caller = m_index->findString("caller"sv, "");
                std::string study_callee = m_index->findString("callee"sv, "");

                std::string dst_callee = route_path->findString("callee"sv, "");

                somi::data::object mo(m_index.get());

                //	mo.setNetworkParams().cid(getLogChainId());
                mo.setNetworkParams().callingAddress(somi::net::Address(study_caller));
                mo.setNetworkParams().calledAddress(somi::net::Address(study_callee));
                mo.setNetworkParams().destAddress(somi::net::Address(dst_callee));

                getStatKeyManager()->analyze(somi::action::eventSentDicomStudy, mo);
            }

            _somiVLOG_INFO(
                "Mark study %s route %s as finished, reason (%s)", m_uid.c_str(), routeUid.c_str(), reason ? reason : "");
            changeIndex();
        }
        // okay, now iterate through all paths, mb time to close study
        // (finally set it as routed)
        bool routed = true;
        for (unsigned int i = 0; i < route_paths->get_num_strs(); i++)
        {
            somi::dsi::str_item* item = route_paths->get_str(i);
            somi::dsi::node* path = itemToNode(item);
            if (path)
            {
                const std::string_view route_uid = route_paths->get_str_name(item);
                if (route_uid.starts_with("log "))
                    continue;

                if (!path->findStr("finished") || path->findStr("updated"))
                {
                    routed = false;
                    break;
                }
            }
        }
        if (routed)
        {
            _somiVLOG_INFO("Mark study %s as finally routed", m_uid.c_str());
            setRouted(true);
        }

        // flush last routing status and notify listeners
        unsigned int new_transfer_status = calculateTransferStatus();

        m_index->add("route_status", static_cast<int>(new_transfer_status));
        changeIndex();

        if (getIPCMessenger())
            getIPCMessenger()->notifyStudyRouted(getUID(), getStorageName(), routeUid, new_transfer_status);
    }

    return true;
}

bool SomiStorageStudyLocal::closeSendPath(const std::string& remoteUid, const std::string& logUid, const char* reason)
{
    if (isReadOnly())
    {
        _somiLOG_ERR("Can't close send path in read-only mode");
        return false;
    }

    if (!remoteUid.length())
        return false;

    somi::dsi::node* path = m_index->findSubStr("send_paths");
    if (!path)
    {
        return false;
    }
    path = path->findSubStr(remoteUid);
    if (!path)
    {
        return false;
    }
    path = path->findSubStr(logUid);
    if (!path)
    {
        return false;
    }

    path->add64("finished"sv, time(0));
    if (reason)
        path->add("reason"sv, reason);

    if ((!reason || !strcmp(reason, "ok")) && !path->findi("analyzed"sv, 0))
    {
        path->add("analyzed"sv, 1);

        std::string study_caller = m_index->findString("caller"sv, "");
        std::string study_callee = m_index->findString("callee"sv, "");

        std::string dst_callee = path->findString("callee"sv, "");

        somi::data::object mo(m_index.get());

        //	mo.setNetworkParams().cid(getLogChainId());
        mo.setNetworkParams().callingAddress(somi::net::Address(study_caller));
        mo.setNetworkParams().calledAddress(somi::net::Address(study_callee));
        mo.setNetworkParams().destAddress(somi::net::Address(dst_callee));

        getStatKeyManager()->analyze(somi::action::eventSentDicomStudy, mo);
    }

    _somiVLOG_INFO("Mark study %s send %s as finished, reason (%s)", m_uid.c_str(), remoteUid.c_str(), reason ? reason : "");

    changeIndex();

    if (getIPCMessenger())
        getIPCMessenger()->notifyStudySent(getUID(), getStorageName(), remoteUid, logUid);

    return true;
}

bool SomiStorageStudyLocal::setComplete()
{
    bool prev_status = SomiStorageStudyDisk::isComplete();

    if (!prev_status)
    {
        if (!SomiStorageStudyDisk::setComplete())
            return false;

        routeStudy();
    }
    return true;
}

bool SomiStorageStudyLocal::buildRoutePaths(
    bool duplicate_study, bool duplicate_image, const somi::data::object& obj, bool force)
{
    somi::dsi::node* route_paths = NULL;

    if (!force && isReadOnly())
        return false;

    route_paths = m_index->findSubStr("route_paths");
    if (!route_paths)
    {
        route_paths = m_index->setMap("route_paths", true, 16, 512, 512);

        if (!route_paths)
        {
            _somiLOG_ERR("Can't add route paths node");
            return false;
        }
        changeIndex();
    }

    bool hasNewPaths = false;
    bool hasUpdatedPaths = false;

    if (!getRouteManager()->getPossibleRoutePaths(
            duplicate_study, duplicate_image, obj, *route_paths, hasNewPaths, hasUpdatedPaths))
        return false;

    if (hasNewPaths || hasUpdatedPaths)
    {
        setRouted(false);
        changeIndex();
        if (hasNewPaths)
            getStorage()->updateStudyDbRouteInfo(*this, "", NULL);
    }
    else if (route_paths->get_num_strs() == 0)
    {
        setRouted(true);
    }

    return true;
}

bool SomiStorageStudyLocal::sendStudy(const std::string& remoteUID, const std::string& logUID) const
{
    return getQueueManager()->queueSend(time(0),
        0,
        std::nullopt,
        getStorageName(),
        getStorageUid(),
        getUID(),
        "",
        "",
        getStudyDetails().c_str(),
        getNumImages(),
        isComplete(),
        remoteUID,
        logUID,
        0);
}

bool SomiStorageStudyLocal::sendStudy(const std::string& logUID,
    const std::string& pathUID,
    const somi::net::Address& address,
    std::optional<unsigned int> priority)
{
    if (isReadOnly())
        return false;

    if (!pathUID.length())
    {
        _somiLOG_WARN("Can't send to remote destination with empty UID field");
        return false;
    }

    somi::dsi::node* send_paths = m_index->findSubStr("send_paths"sv);
    if (!send_paths)
    {
        send_paths = m_index->setMap("send_paths"sv, true, 16);

        if (!send_paths)
        {
            _somiLOG_ERR("Memory exhausted, can't add send path!");
            return false;
        }
        changeIndex();
    }

    somi::dsi::node* send_path = send_paths->findSubStr(pathUID);

    if (!send_path)
    {
        send_path = send_paths->setMap(pathUID, true, 16, 256, 512);

        if (!send_path)
        {
            _somiLOG_ERR("Memory exhausted, can't add send path!");
            return false;
        }
        send_path->add("ae"sv, address.path().toString());
        send_path->add("host"sv, address.host().tcp_hostname());
        send_path->add("port"sv, address.port().tcp_port());
        if (priority.has_value())
            send_path->add("priority"sv, static_cast<int>(priority.value()));

        changeIndex();
    }

    somi::dsi::node* log_path = send_path->findSubStr(logUID);

    if (log_path)
    {
        _somiVLOG_WARN("Found duplicated log entry '%s'->'%s'", pathUID.c_str(), logUID.c_str());
    }
    else
    {
        log_path = send_path->setMap(logUID, true, 16, 256, 512);

        if (!log_path)
        {
            _somiLOG_ERR("Memory exhausted, can't add send path!");
            return false;
        }

        changeIndex();
    }

    log_path->add64("started"sv, static_cast<uint64_t>(time(NULL)));

    changeIndex();

    _somiVLOG_WARN("Sending study %s:[%s] to %s:%s:%s priority %s",
        getUID().c_str(),
        getStudyDetails().c_str(),
        pathUID.c_str(),
        address.toString().c_str(),
        logUID.c_str(),
        priority.has_value() ? std::to_string(priority.value()).c_str() : "DEF");

    time_t timeNow = time(0), delayTime = 0;
    time_t created = static_cast<time_t>(getDateTimeCreated() / 1000);
    if (!created || created > timeNow)
    {
        created = timeNow;
    }

    unsigned int data_delay = getDataDelay();
    if (data_delay > 0)
    {
        delayTime = created + data_delay;
    }

    return getQueueManager()->queueSend(timeNow,
        0,
        priority,
        getStorageName(),
        getStorageUid(),
        getUID(),
        "",
        "",
        getStudyDetails().c_str(),
        getNumImages(),
        isComplete(),
        pathUID,
        logUID,
        delayTime);
}

bool SomiStorageStudyLocal::routeStudy(bool force)
{
    bool atLeastOneRouted = false;
    std::string str;
    somi::dsi::node* route_paths = NULL;

    if (!force && isRouted())
        return true;

    route_paths = m_index->findSubStr("route_paths");
    if (!route_paths)
    {
        _somiLOG_WARN("Trying to route study but paths are empty");
    }
    else
    {
        for (unsigned int i = 0; i < route_paths->get_num_strs(); i++)
        {
            somi::dsi::str_item* item = route_paths->get_str(i);
            somi::dsi::node* ritem = itemToNode(item);
            time_t finished = ritem->findi64("finished", 0);
            time_t updated = ritem->findi64("updated", 0);

            if (force || !finished || updated)
            {
                const std::string route_uid{ route_paths->get_str_name(item) };
                time_t last_release_time = 0;
                int64_t data_delay = getDataDelay(&last_release_time);
                _somiVLOG_DEBUG("Data delay = %" PRIi64, data_delay);

                int64_t study_delay = ritem ? ritem->findi64("delay", 0) : 0;
                _somiVLOG_DEBUG("Condition delay = %" PRIi64, study_delay);

                if (data_delay > study_delay)
                    study_delay = data_delay;

                _somiVLOG_DEBUG("Okay, route delay = %" PRIi64, study_delay);

                time_t timeNow = time(0), delayTime = 0;
                time_t created = static_cast<time_t>(getDateTimeCreated() / 1000);
                time_t last_added = static_cast<time_t>(m_index->findu64("last_added", 0) / 1000);

                if (!last_added)
                {
                    last_added = static_cast<time_t>(getDateTimeModified() / 1000);
                }

                if (!created || (created > timeNow))
                {
                    created = timeNow;
                }

                if (created > last_added)
                    last_added = created;

                if (last_added > timeNow)
                    last_added = timeNow;

                if (study_delay > 0)
                {
                    delayTime = created + study_delay;
                }

                _somiVLOG_DEBUG("route delay unix time = %lld", static_cast<long long>(delayTime));

                getQueueManager()->queueRoute((force || updated) ? timeNow : last_added,
                    last_release_time,
                    std::nullopt,
                    getStorageName(),
                    getStorageUid(),
                    getUID(),
                    "",
                    "",
                    getStudyDetails().c_str(),
                    getNumImages(),
                    isComplete(),
                    route_uid,
                    delayTime);

                if (updated && !isReadOnly())
                {
                    ritem->remove("updated");
                    changeIndex();
                }
                atLeastOneRouted = true;
            }
            else
            {
                // check if study came < 24 hours ago, trying to get list of not routed images
                if ((time(NULL) - finished) <= DAYs(1))
                {
                    // TODO: need good strategy here
                }
            }
        }
    }

    if (!atLeastOneRouted)
    {
        // seems like all paths closed and all images routed ?
        setRouted(true);
    }
    else
    {
        if (isRouted())
            // new image! clear the 'routed' flag
            setRouted(false);
    }

    return true;
}

bool SomiStorageStudyLocal::routeAllImages()
{
    std::string dateSent;
    somi::dsi::node *imageList = NULL, *sent = NULL, *route_paths = NULL;

    if (isRouted())
        return true;

    imageList = m_index->findSubStr("objects"sv);
    if (!imageList)
    {
        _somiVLOG_DEBUG("No images to route (study %s)", m_uid.c_str());

        return true;
    }
    route_paths = m_index->findSubStr("route_paths");
    if (!route_paths)
    {
        _somiVLOG_WARN("No route paths for study %s", m_uid.c_str());
        return true;
    }

    sent = m_index->findSubStr("sent");

    // iterate through routing paths
    for (unsigned int i = 0; i < route_paths->get_num_strs(); i++)
    {
        // now iterate through study images
        somi::dsi::node* sent_images = NULL;
        const std::string_view dest_guid = route_paths->get_string(route_paths->get_str(i));

        // find list of sent images to destination dest_guid
        if (sent)
        {
            sent_images = sent->findSubStr(dest_guid);
        }
        else
        {
            sent_images = NULL;
        }
        for (unsigned int j = 0; j < imageList->get_num_strs(); j++)
        {
            bool image_sent = false;
            const std::string_view image_uid = imageList->get_string(imageList->get_str(j));

            if (sent_images)
            {
                if (!sent_images->find(image_uid, dateSent))
                {
                    image_sent = true;
                }
            }

            if (!image_sent)
            {
                // now just add image to router queue
            }
        }
    }

    return true;
}

bool SomiStorageStudyLocal::routeImage(const char* /*image_uid*/)
{
    somi::dsi::node* route_paths = NULL;

    if (isRouted())
        return true;

    route_paths = m_index->findSubStr("route_paths");
    if (!route_paths)
    {
        _somiLOG_WARN("Trying to route image but paths are empty");
        return true;
    }
    for (unsigned int i = 0; i < route_paths->get_num_strs(); i++) {}

    return true;
}

int SomiStorageStudyLocal::rdlock()
{
    if (isStorageItemRemoved())
        return -666;
    int r = m_rwlocker->rdlock();
    if (!r)
    {
        if (isStorageItemRemoved())
            return -666;
        return SomiStorageItem::rdlock();
    }

    return r;
}

int SomiStorageStudyLocal::wrlock()
{
    if (isStorageItemRemoved())
        return -666;
    int r = m_rwlocker->wrlock();
    if (!r)
    {
        if (isStorageItemRemoved())
            return -666;
        return SomiStorageItem::wrlock();
    }

    return r;
}

int SomiStorageStudyLocal::tryrdlock()
{
    if (isStorageItemRemoved())
        return -666;
    int r = m_rwlocker->tryrdlock();
    if (!r)
    {
        if (isStorageItemRemoved())
            return -666;
        return SomiStorageItem::tryrdlock();
    }

    return r;
}

int SomiStorageStudyLocal::trywrlock()
{
    if (isStorageItemRemoved())
        return -666;
    int r = m_rwlocker->trywrlock();
    if (!r)
    {
        if (isStorageItemRemoved())
            return -666;
        return SomiStorageItem::trywrlock();
    }

    return r;
}

int SomiStorageStudyLocal::unlock(bool flushChanges)
{
    if (!isReadOnly())
    {
        if (flushChanges)
        {
            if (!flushIndex())
            {
                _somiVLOG_ERR("Unable to flush study %s database", getUID().c_str());
            }
        }
    }
    int r = m_rwlocker->unlock();

    if (!r)
    {
        return SomiStorageItem::unlock(flushChanges);
    }

    return r;
}

bool SomiStorageStudyLocal::unlink(unsigned int* count, uint64_t* size)
{
    unsigned int count_ = 0;
    uint64_t size_ = 0;

    if (!somi::fsutil::removeDirectory(m_datasetPath, &count_, &size_))
    {
        _somiVLOG_ERR("Unable to delete study folder '%s'!!!", m_datasetPath.c_str());
    }
    if (m_datasetPath != m_metadataPath)
    {
        if (!somi::fsutil::removeDirectory(m_metadataPath, &count_, &size_))
        {
            _somiVLOG_ERR("Unable to delete study folder '%s'!!!", m_metadataPath.c_str());
        }
    }
    _somiVLOG_WARN("Remove study %s, %s, %u files, %" PRIu64 " bytes", m_uid.c_str(), getStudyDetails().c_str(), count_, size_);
    m_db_changed = 0;
    m_num_db_changes = 0;
    m_inmemory_db_timestamp = 0;

    if (count)
        *count = count_;

    if (size)
        *size = size_;

    return true;
}

SomiStorageLocalStandard::SomiStorageLocalStandard(const SomiStorageManager::index_type& index, std::string dbcon_params)
: SomiStorageLocal(StorageType::standard, index, dbcon_params)
{
}

SomiStorageLocalVNA::SomiStorageLocalVNA(const SomiStorageManager::index_type& index, std::string dbcon_params)
: SomiStorageLocal(StorageType::vna, index, dbcon_params)
{
}
