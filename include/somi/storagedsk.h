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

#ifndef NSSOMI_STORAGE_DISK_H
#define NSSOMI_STORAGE_DISK_H

#include <somi/storagebase.h>
#include <somi/database.h>

#include "json/json.h"

#define STUDY_IMAGE_PARAMS_DELIMITER "|"

// number of dsi inmemory changes before we'll reload it to defragment heap
#define STORAGE_INDEX_INMEMORY_CHANGES_LIMIT 300

#ifdef _ROUTE_STRESS_TESTING_
// time to reload changed dsi to defragment heap
#define STORAGE_INDEX_INMEMORY_CHANGES_TIMEOUT 10 * 60
// heap optimization timer
#define STORAGE_INDEX_COMPACT_HEAP_TIME 5 * 60
#else
// time to reload changed dsi to defragment heap
#define STORAGE_INDEX_INMEMORY_CHANGES_TIMEOUT 60 * 60
// heap optimization timer
#define STORAGE_INDEX_COMPACT_HEAP_TIME 30 * 60
#endif

// timeout for check storage free space and try to run fifo auto-delete
#define STORAGE_CHECK_STORAGE_SIZE_TIME 60

class SomiStorageImageDisk : public SomiStorageImage
{
public:
    SomiStorageImageDisk()
    {
    }
    SomiStorageImageDisk(const SomiStorageImageDisk& that);
    SomiStorageImageDisk(const std::string& SOPInstanceUID, const somi::dsi::node* data);
    SomiStorageImageDisk(const std::string& SOPInstanceUID, const DcmFileFormat* data);

    ~SomiStorageImageDisk() override;

    const std::string& getPathDicom() const override
    {
        return m_path_dicom;
    }

    void setPathDicom(const std::string& path)
    {
        m_path_dicom = path;
    }

    const std::string& getPathDSI() const override
    {
        return m_path_dsi;
    }

    void setPathDSI(const std::string& path)
    {
        m_path_dsi = path;
    }

    void release() override;

protected:
private:
    std::string m_path_dicom;
    std::string m_path_dsi;
};

class SomiStorageStudyDisk : public SomiStorageStudy
{
public:
    SomiStorageStudyDisk(std::string uid, std::string def_charset);

    SomiStorageStudyDisk(const SomiStorageStudyDisk&) = delete;
    SomiStorageStudyDisk& operator=(const SomiStorageStudyDisk&) = delete;

    ~SomiStorageStudyDisk() override;

    virtual bool create(const somi::net::DicomSession& session,
        const std::string& datasetPath,
        const std::string& metadataPath,
        DcmFileFormat* dff,
        const somi::list& data_params);

    virtual bool open(const std::string& datasetPath,
        const std::string& metadataPath,
        bool validateDCM,
        bool validateDSI,
        uint64_t* study_size = NULL,
        unsigned int* image_num = NULL);

    virtual bool addImage(const somi::net::DicomSession& session,
        const char* path,
        const std::string& SOPClassUID,
        const std::string& SOPInstanceUID,
        DcmFileFormat* dff,
        const somi::list& data_params,
        somi::dsi::node* image_dsi = NULL,
        uint64_t* image_size = NULL,
        uint64_t* index_size = NULL);

    bool removeImage(const std::string& SOPInstanceUID, uint64_t* image_size, uint64_t* dsi_size) override;

    OFCondition replaceImage(bool register_duplicate,
        const somi::net::DicomSession& session,
        const std::string& SOPInstanceUID,
        const std::string& fileName,
        DcmFileFormat* dff,
        const somi::list& data_params,
        uint64_t* old_image_size = NULL,
        uint64_t* old_dsi_size = NULL,
        uint64_t* new_image_size = NULL,
        uint64_t* new_dsi_size = NULL) override;

    const somi::dsi::node* getIndex() const override
    {
        return m_index.get();
    }

    std::unique_ptr<SomiStorageImage> allocImage(bool dsi, std::string SOPInstanceUID, bool toUTF8) const override;

    OFCondition updateObject(std::string InstanceUID,
        const std::function<bool(const DcmDataset& dset, SomiStorageObjectUpdater& updater)>& handler) override;

    const std::string& getDatasetPath() const
    {
        return m_datasetPath;
    }
    const std::string& getMetadataPath() const
    {
        return m_metadataPath;
    }
    std::string getIndexFilePath() const;
    // get 'root image' (base for study dsi) instance uid
    std::string getIndexInstanceUid() const;

    bool getSeriesData(const std::function<void(const std::string& seriesUID, const somi::dsi::node& data)>& reader,
        bool toUTF8) const override;

    bool getListOfImages(std::vector<somi::storage::ObjectInfo>& list) const override;
    bool getListOfImages(somi::dsi::node& list, bool onetoone) const override;
    bool getListOfSeries(std::set<std::string>& series) const override;

    unsigned int getNumberOfSeries() const override;
    unsigned int getNumberOfSeriesInstances(const std::string& series_uid) const override;

    bool getListOfSeriesImages(const std::string& seriesUID, std::vector<somi::storage::ObjectInfo>& list) const override;
    bool getListOfImageSOPClassesAndTransferSyntaxes(
        std::unordered_map<std::string, std::unordered_map<std::string, int>>& list) const override;

    bool getListOfModalities(std::set<std::string>& list) const override;
    bool getListOfModalitiesSeries(std::map<std::string, std::vector<std::string>>& list) const override;

    bool getRoutePathImages(
        bool onlyNotRouted, const std::string& routeUid, std::list<deImageRouteParams>& list, bool& hasImages) override;
    bool getSendPathImages(bool onlyNotSent,
        const std::string& remoteUid,
        const std::string& logUid,
        std::list<deImageRouteParams>& list,
        bool& hasImages) override;

    bool getSendStatus(const somi::net::Address& calledAddress, std::string& sStatus) override;

    // commitment
    bool getListOfNotCommitedImages(
        const std::string& remoteUid, const std::string& logUid, std::list<deImageRouteParams>& list) const override;
    bool commitStart(const std::string& transactionUid, const std::string& dest_guid, const std::string& log_uid) override;
    bool commitFinish(const std::string& transactionUid, Uint16 status) override;

    bool commitImage(const std::string& transactionUid, const std::string& image_uid, Uint16 status) override;
    bool commitImages(const std::string& transactionUid, somi::list& success, somi::list& fail) override;

    bool getLocalAE(somi::net::Address& addr) override;
    bool getSourceAE(somi::net::Address& addr, off_t n) override;
    bool getSourceCID(uint64_t& cid, off_t n) override;

    unsigned int isOnHold() const override;
    bool setHold(unsigned int value) override;

    bool isRouted() const override;
    void setRouted(bool value);

    unsigned int getRouteStatus() const override;
    unsigned int updateRouteStatus() override;

    unsigned int getCommitStatus() const override;

    uint64_t getSize() const override;

    std::string pathObject(const std::string& SOPInstanceUID) const override;

    bool hasObject(const std::string& SOPInstanceUID, std::string_view SOPClassUID = std::string_view{}) override;

    std::string getStudyDetails() const override;

    // change study status
    bool updateStatus(std::string_view status);
    std::string getStatus() const;

    bool setCompressed(bool value) override;

    uint64_t timeCreated() const;
    uint64_t timeModified() const;
    uint64_t timeLastRouted() const;

    OFDateTime getOFDateTimeCreated() const override;
    OFDateTime getOFDateTimeModified() const override;
    OFDateTime getOFDateTimeLastRouted() const override;

    uint64_t getDateTimeCreated() const override;
    uint64_t getDateTimeModified() const override;
    uint64_t getDateTimeLastRouted() const override;
    uint64_t getDateTimeCompleted() const override;

    bool setComplete() override;
    bool resetComplete() override;
    bool isComplete() const override;

    bool getMPPSStatus(const std::string& destUid, std::string& mppsUid, std::string& status) override;
    bool setMPPSStatus(const std::string& destUid, const std::string& mppsUid, std::string status) override;

    bool checkImageSent(const std::string& dest_guid, const std::string& image_uid) const;
    bool markImageSent(const somi::net::DicomSession& session,
        const std::string& dest_guid,
        const std::string& image_uid,
        bool sent_okay,
        uint64_t start_time_ms,
        uint64_t end_time_ms,
        uint64_t size,
        const std::string& log_uid,
        const char* status) override;
    bool updateSendPath(
        const somi::net::DicomSession& session, const std::string& dest_guid, const std::string& log_uid) override;
    bool removeImageFromSent(const std::string& image_uid);

    // encode input uid to secure path name
    static std::string uidToName(std::string_view SOPInstanceUID);
    // decode result of uidToName() function back to normal uid
    static std::string nameToUid(std::string_view FileName);

    bool getRoutingInfo(const std::string& pathUid, SomiStorageRouteParams& params) const override;
    bool getRoutingInfo(std::list<SomiStorageRouteParams>& params) const override;

    bool getConnectionInfo(
        const std::function<void(uint64_t cid, const somi::storage::ConnectionInfo& info)>& reader) const override;

    bool getObjectReceiveInfo(const std::function<void(const std::string& instanceUID,
            const std::string& seriesUID,
            const std::list<somi::storage::ObjectReceiveInfo>& info)>& reader) const override;

    unsigned int getNumImages(void) const override;

    uint64_t dbChangeTime() const
    {
        return m_db_changed;
    }

    uint64_t dbInmemoryTime() const
    {
        return m_inmemory_db_timestamp;
    }

    unsigned int dbNumChanges() const
    {
        return m_num_db_changes;
    }

    bool flushChanges() override;

    void changeIndex() override;

protected:
    uint64_t m_timestamp;
    volatile uint64_t m_db_changed;
    volatile uint64_t m_inmemory_db_timestamp;
    volatile unsigned int m_num_db_changes;
    std::unique_ptr<somi::dsi::node> m_index;

    std::string m_datasetPath;
    std::string m_metadataPath;

    bool m_routed;
    unsigned int m_onhold;

    unsigned int calculateTransferStatus() const;
    unsigned int calculateCommitStatus() const;

    bool reloadIndex();
    bool flushIndex(bool force = false);

    enum entryCheckResult
    {
        ecrNormal = 0,
        ecrAdded,
        ecrFailed
    };

    entryCheckResult checkEntry(const std::string& dcm_path,
        const std::string& dsi_path,
        const std::string& name,
        bool validateDCM,
        bool validateDSI,
        somi::dsi::node* imageList);
    bool makeDSIFromDCM(const std::string& src, const std::string& dst);
    virtual bool reindex();

    virtual bool replaceDicomIndex(DcmFileFormat* dff);
    virtual unsigned int getDataDelay(time_t* last_release_time = nullptr) const;

private:
    volatile uint64_t m_dicom_size;
};

class SomiStorageDisk : public SomiStorage
{
public:
    SomiStorageDisk(StorageType type) : SomiStorage(type)
    {
    }

    bool open(bool create_folders, const std::string& path, const std::string& datasetPath, const std::string& metadataPath);

    virtual std::string calcStudyDatasetPath(const std::string& uid) const;
    virtual std::string calcStudyMetadataPath(const std::string& uid) const;
    virtual std::string calcWorkitemPath(const std::string& uid, bool check_old_schemas) const;

    // search disk for studies and return [study uid=path to study] pairs
    virtual bool loadListOfStudies(somi::list& list) const;
    virtual bool loadListOfWorkitems(somi::list& list) const;

    DcmInputStream* getObjectStream(const std::string& studyUid, const std::string& objectUid) const override;

    std::string getIncomingPath() const override;
    std::string getWorklistPath() const override;

    const std::string& getDatasetPath() const
    {
        return m_datasetPath;
    }
    const std::string& getMetadataPath() const
    {
        return m_metadataPath;
    }

protected:
    std::string m_path;
    std::string m_datasetPath;
    std::string m_metadataPath;
    virtual std::string calcStudyPathOld1(const std::string& uid) const;

    // UPS
    OFCondition createUPS(
        const somi::net::DicomSession& session, const std::string& SOPInstanceUID, const somi::dsi::node& obj) override;
    OFCondition updateUPS(
        const somi::net::DicomSession& session, const std::string& SOPInstanceUID, const somi::dsi::node& obj) override;
    OFCondition retrieveUPS(
        const somi::net::DicomSession& session, const std::string& SOPInstanceUID, somi::dsi::node& result) override;
    OFCondition deleteUPS(const somi::net::DicomSession& session, const std::string& SOPInstanceUID) override;

    // HL7
    OFCondition addHL7Message(
        const std::string& uid, const somi::net::HL7Session& session, const somi::hl7::Message& msg) override;
    OFCondition loadHL7Message(const std::string& uid, std::string& msg) override;
    OFCondition getHL7Message(const std::string& uid, somi::hl7::Message& msg) override;
    OFCondition getHL7MessageMeta(const std::string& uid, somi::net::HL7Session& session) override;
    OFCondition updateHL7Message(const std::string& uid, const somi::hl7::Message& msg) override;
    OFCondition deleteHL7Message(const std::string& uid) override;

    /**
     * Retrieves the file path of an HL7 message based on its UID.
     * Generates a path using a hash function to distribute messages across storage directories.
     * @param uid - input, a unique identifier for the HL7 message, used to construct the file path.
     * @return The full path to the corresponding HL7 message file.
     */
    std::string getHL7FilePathByUid(const std::string& messageUid);

    /**
     * Retrieves the file path of the metadata associated with an HL7 message based on its UID.
     * Generates a path using a hash function to distribute metadata files across storage directories.
     * @param uid - input, the UID of the HL7 message.
     * @return The full path to the corresponding HL7 metadata file.
     */
    std::string getHL7MetadataFilePathByUid(const std::string& messageUid);

private:
    /**
     * Saves an HL7 message to a specified file path.
     * Opens the file in write mode and writes the message content to it.
     * @param msg - input, the HL7 message content to be saved.
     * @param path - input, the path where the message file will be saved.
     * @return true if the message is successfully saved, otherwise false.
     */
    bool saveMessageToFile(const std::string& msg, const std::string& path);
};

#endif
