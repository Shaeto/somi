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

#ifndef NSSOMI_STORAGE_LOCAL_H
#define NSSOMI_STORAGE_LOCAL_H

#ifdef HAVE_INTTYPES_H
#include <inttypes.h>
#endif

#include <somi/storagedsk.h>
#include <somi/dataobj.h>
#include <somi/database-pgsql.h>
#include <somi/storages.h>
#include <somi/utils/list.h>
#include <somi/concepts.h>

#include <map>
#include <atomic>

class DcmDataset;
class DcmFileFormat;
class SomiDatabase;
class SomiStorage;

namespace somi
{
namespace automation
{
struct DelayedParams;
}
}

#define STORAGE_REMOVE_OBSOLETE_STUDIES_TIME 60 * 60
#define STORAGE_REMOVE_OBSOLETE_ORDERS_TIME 4 * 60 * 60
#define STORAGE_REMOVE_OBSOLETE_PATIENTS_TIME 24 * 60 * 60

#ifdef _DEBUG
#define STORAGE_COMPRESS_STUDIES_TIME 1 * 60
#else
#define STORAGE_COMPRESS_STUDIES_TIME 13 * 60
#endif

#define STORAGE_VNA_MIGRATE_STUDIES_TIME 30

#define STORAGE_VNA_UNLOAD_STUDY_FROM_CACHE_TIME 15 * 60

class SomiStorageStudyLocal : public SomiStorageStudyDisk
{
public:
    SomiStorageStudyLocal(std::string uid, std::string def_charset);
    ~SomiStorageStudyLocal() override;

    bool create(const somi::net::DicomSession& session,
        const std::string& datasetPath,
        const std::string& metadataPath,
        DcmFileFormat* dff,
        const somi::list& data_params) override;

    int rdlock() override;
    int wrlock() override;
    int tryrdlock() override;
    int trywrlock() override;

    bool addImageFilterDelayParams(const std::string& instanceUID, const std::list<somi::automation::DelayedParams>& params);
    bool applyDelayedFilter(const std::string& refuid) override;

    // purge study files and objects from storage
    bool unlink(unsigned int* count, uint64_t* size);

    // send and route engine
    bool closeRoutePath(const std::string& routeUid, const char* reason) override;

    bool buildRoutePaths(bool duplicate_study, bool duplicate_image, const somi::data::object& obj, bool force);
    bool routeImage(const char* image_uid);
    bool routeAllImages();
    bool routeStudy(bool force = false);
    bool closeSendPath(const std::string& remoteUid, const std::string& logUid, const char* reason) override;

    bool sendStudy(const std::string& remoteUID, const std::string& logUID) const;
    bool sendStudy(const std::string& logUID,
        const std::string& pathUID,
        const somi::net::Address& address,
        std::optional<unsigned int> priority) override;

    bool recreateFromNextObject() const
    {
        return m_recreateFromNextObject;
    };

    bool replaceDicomIndex(DcmFileFormat* dff) override;

    int unlock(bool flushChanges) override;

    bool setComplete() override;

protected:
private:
    OFReadWriteLock* m_rwlock;
    OFReadWriteLocker* m_rwlocker;
    bool m_recreateFromNextObject;

    bool reindex() override;
};

class SomiStorageLocal : public SomiStorageDisk, public somi::parallel::worker, public somi::parallel::waiting
{
public:
    enum entryStatus
    {
        entSuccessful = 0,
        entUnknown,
        entBusy
    };
    enum getStudyStatus
    {
        gesFailed = 0,
        gesFound,
        gesFoundUpdated,
        gesCreated
    };

public:
    SomiStorageLocal(StorageType type, const SomiStorageManager::index_type& index, std::string dbcon_params);

    ~SomiStorageLocal() override;

    OFCondition open(const std::string& path,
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
        unsigned int orderMaxLiveTime);

    void close() override;
    void remove() override;
    void cancel() override;

    OFCondition newObject(const somi::net::DicomSession& session,
        std::unique_ptr<somi::data::object> dataset,
        const somi::list& data_params,
        bool* isNewImage = nullptr,
        bool* isNewStudy = nullptr,
        std::string* objStudyUID = nullptr,
        std::string* objDescription = nullptr) override;

    void setLogStorage(SomiLogStorageInterface* log) override;

    unsigned long getNumStudies(void) const override;
    unsigned long getNumHL7(void) const override;
    unsigned long getNumImages(void) const override;

    uint64_t getSize() const override;

    uint64_t getQuotaSize() const override;
    void setQuotaSize(uint64_t value) override;

    uint64_t getQuotaHeadroomSize() const override;
    void setQuotaHeadroomSize(uint64_t value) override;

    unsigned long getQuotaNumStudies() const override;
    void setQuotaNumStudies(unsigned long num) override;

    unsigned int getStudyMaxLiveTime() const override;
    void setStudyMaxLiveTime(unsigned int value) override;

    unsigned int getOrderMaxLiveTime() const override;
    void setOrderMaxLiveTime(unsigned int value) override;

    unsigned int getHL7MaxLiveTime() const override;
    void setHL7MaxLiveTime(unsigned int value) override;

    bool getOverwriteImages() const override;
    void setOverwriteImages(bool value) override;

    bool getOverwriteStudies() const override;
    void setOverwriteStudies(bool value) override;

    bool canStore() const override;
    bool isActive() const override
    {
        return true;
    }

    SomiStorageStudy* getStudy(const std::string& SOPInstanceUID, bool wrlock) override;

    void getListOfStudies(somi::list& list, bool onetoone = true) override;
    void getListOfOrders(somi::list& list, bool onetoone = true) override;

    bool setCompleteStudy(SomiStorageStudy& study) override;
    bool setHoldStudy(SomiStorageStudy& study, unsigned int value) override;
    bool closeStudyRoutePath(SomiStorageStudy& study, const std::string& routeUid, const char* reason) override;

    void askToDeleteStudy(const std::string& studyUid, const std::string& seriesUid, const std::string& objectUid) override;
    void askToHoldStudy(const std::string& studyUid) override;
    void askToUnholdStudy(const std::string& studyUid) override;

    void askToCheckStorageSize(uint64_t delta);
    void askToRemoveObsoleteStudies();
    void askToRemoveObsoleteOrders();

    bool setStudyCompressed(const std::string& studyUid, bool value) override;

    bool checkStudyDeleteRequested(const std::string& uid) const;

    bool isStudyExists(const std::string& SOPInstanceUID) override;
    // find and return Study SOP Instance UID which contains required Object
    // empty string if object not found
    std::string findObjectStudy(std::string SOPInstanceUID) override;

    // find and return Study SOP Instance UID which contains required Series
    // empty string if object not found
    std::string findSeriesStudy(const std::string& SOPInstanceUID) override;

    bool createStudyDbRecord(std::string studyUid) override;
    bool updateStudyDbRecord(SomiStorageStudy& study, const somi::dsi::node* prev_index) override;
    bool updateStudyDbRouteInfo(SomiStorageStudy& study, const std::string& route_uid, const char* reason) override;

    // HL7
    OFCondition addHL7Message(
        const std::string& uid, const somi::net::HL7Session& session, const somi::hl7::Message& msg) override;
    OFCondition updateHL7Message(const std::string& uid, const somi::hl7::Message& msg) override;
    OFCondition deleteHL7Message(const std::string& uid) override;

    // bool getFilteredHL7Data(const HL7QueryParams& params, Json::Value& json, int& totalCount) override;

    bool saveBadFileForSupportTeam(const std::string& filename, DcmDataset* imageDataSet) override;

    // get list of studies (uids)
    // todo - remove this method
    //    void getList(somi::list& list, bool onetoone = true);

    unsigned int getCount();

    bool cfind(const deDicomQuery& qp,
        DB_QUERY_CLASS root,
        DE_QUERY_LEVEL level,
        const somi::dsi::node& obj,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched) override;

    bool removeImage(const std::string& studyUid, const std::string& imageUid);

    OFCondition replaceImage(bool register_duplicate,
        const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& imageUid,
        const std::string& fileName,
        DcmFileFormat* dff,
        const somi::list& data_params) override;

    OFCondition replaceImage(bool register_duplicate,
        const somi::net::DicomSession& session,
        SomiStorageStudy* study,
        const std::string& imageUid,
        const std::string& fileName,
        DcmFileFormat* dff,
        const somi::list& data_params) override;

    std::string getStatusMessage() const override;

    // UPS
    bool cfind_worklist(const deDicomQuery& qp,
        const somi::dsi::node& obj,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched) override;
    OFCondition createUPS(
        const somi::net::DicomSession& session, const std::string& SOPInstanceUID, const somi::dsi::node& obj) override;
    OFCondition updateUPS(
        const somi::net::DicomSession& session, const std::string& SOPInstanceUID, const somi::dsi::node& obj) override;
    OFCondition deleteUPS(const somi::net::DicomSession& session, const std::string& SOPInstanceUID) override;

protected:
    std::string m_status_message;

    getStudyStatus getStudy(
        SomiStorageStudyLocal** entry, const std::string& SOPInstanceUID, bool wrlock, DcmFileFormat* dff = NULL);

    getStudyStatus getOrCreateStudy(const somi::net::DicomSession& session,
        SomiStorageStudyLocal** entry,
        const std::string& SOPInstanceUID,
        bool wrlock,
        DcmFileFormat* dff,
        const somi::list& data_params);


    entryStatus tryGetStudy(const std::string& SOPInstanceUID, bool wrlock, SomiStorageStudyLocal** study);

    // удаляет nWindowWidth старейших исследований
    // approver может прервать удаление в любой момент возвратив false
    bool unlinkOldest(
        std::string* unlinkedStudyUID, bool onlyObsolete, int nWindowWidth, somi::OptionalInvocableR<bool> auto&& approver);

    deletionStatus tryRemoveStudy(const std::string& SOPInstanceUID) override;

    // flush meta data from memory cache to disk
    void flushMeta(unsigned int max_sec_db_unflushed);
    // unload oldest studies for memory
    void unloadOldest(int max_lag_sec);

    void changeSizes(long delta_studies, long delta_images, long delta_hl7, int64_t delta_size);

private:
    SomiStorageManager::index_type m_entry_index;
    std::string m_dbcon_params;

    bool m_opened;

    // true if this storage is overfilled and can't receive new objects
    std::atomic<bool> m_overfilled;

    typedef std::map<std::string, SomiStorageStudyLocal*> studies_hash_map;
    studies_hash_map m_active_studies;

    mutable std::shared_mutex m_mutexData;
    mutable std::shared_mutex m_mutexState;

    // storage quota size, bytes
    std::atomic<uint64_t> m_quota_size;
    // storage quota size headroom, bytes
    std::atomic<uint64_t> m_quota_headroom;

    // storage quota for number of studies
    std::atomic<unsigned long> m_quota_studies;
    // storage quota for number of images
    std::atomic<unsigned long> m_quota_images;

    // максимальное время жизни исследования, секунды
    std::atomic<unsigned int> m_study_max_live_time;
    // максимальное время жизни заказа, секунды
    std::atomic<unsigned int> m_order_max_live_time;
    // максимальное время жизни HL7, секунды
    std::atomic<unsigned int> m_hl7_max_live_time;

    // переписывать оригинальный объект дубликатом ?
    std::atomic<bool> m_overwriteImages;
    // переписывать исследование при появлении дубликата ?
    std::atomic<bool> m_overwriteStudies;

    // storage current num of studies
    std::atomic<unsigned long> m_numStudies;
    // storage current num of objects
    std::atomic<unsigned long> m_numImages;
    // storage current num of hl7 messages
    std::atomic<unsigned long> m_numHL7;
    // storage current size, bytes
    std::atomic<uint64_t> m_size;

    bool m_bIncomingEnabled;

    std::atomic<bool> m_force_remove_obsolete_studies;
    std::atomic<bool> m_force_remove_obsolete_orders;
    std::mutex m_checkStorageRequestsMutex;
    mutable std::mutex m_manageStudyRequestsMutex;

    struct _checkStorageRequest
    {
        uint64_t size;
        _checkStorageRequest* next;
    };
    _checkStorageRequest* volatile m_checkRequestsList;

    typedef enum
    {
        SMA_Remove = 0,
        SMA_Hold,
        SMA_Unhold
    } DE_StudyManageAction;

    struct _manageStudyRequest
    {
        std::string studyUid;
        DE_StudyManageAction action;
        _manageStudyRequest* next;
    };
    _manageStudyRequest* volatile m_manageRequestsList;

    somi::list m_study_migration_list, m_order_migration_list;

    bool tryToManageRequestedStudies();
    void freeManageStudyRequestList();
    bool removeStudy(SomiStorageStudy* study);

    // returns true if found and removed old study
    bool removeObsoleteStudies();

    // returns true if found and removed old order
    bool removeObsoleteOrders();

    uint64_t getRequestedStorageSize();
    void checkStorageSize(uint64_t delta);

    bool openStudyDatabase();
    void closeStudyDatabase();

    void processIncomingImages();

    SomiStorageStudyLocal* findStudy(const std::string& SOPInstanceUID);
    bool unlinkStudy(SomiStorageStudyLocal* study, const std::string* uid = NULL);

    SomiDatabase* m_db;

    void routeUnfinishedStudies();
    void compressStudies();

    void run() override;

    bool m_run_study_migration;
    bool m_run_order_migration;

    void migrate_database();
    bool find_lost_studies(unsigned int limit);
    bool find_lost_workitems(unsigned int limit);
    void free();
};

class SomiStorageLocalStandard : public SomiStorageLocal
{
public:
    SomiStorageLocalStandard(const SomiStorageManager::index_type& index, std::string dbcon_params);
};

class SomiStorageLocalVNA : public SomiStorageLocal
{
public:
    SomiStorageLocalVNA(const SomiStorageManager::index_type& index, std::string dbcon_params);
};

#endif
