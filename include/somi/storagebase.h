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

#ifndef NSSOMI_STORAGE_BASE_H
#define NSSOMI_STORAGE_BASE_H

#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/dcistrma.h> /* for class DcmInputStream */
#include <dcmtk/dcmdata/dcfilefo.h> /* for class DcmInputStream */

#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/ofstd/ofdatime.h>

#include <somi/utils/list.h>
#include <somi/logfactory.h>
#include <somi/enums.h>
#include <somi/dsi.h>
#include <somi/dataobj.h>
#include <somi/net/address.h>
#include <somi/net/session.h>

#include <json/value.h>

#include <memory>
#include <set>
#include <list>
#include <functional>
#include <optional>
#include <atomic>

enum class StorageType
{
    standard,
    vna
};

class DcmFileFormat;
class DcmDataset;
class deDicomQuery;
class SomiStorage;
class HL7QueryParams;

namespace somi
{

namespace hl7
{
class Message;
}

namespace storage
{

/// структура представления информации о сетевом соединении
struct ConnectionInfo
{
    /// URL адреса отправителя запроса
    std::string caller;

    /// URL адреса получателя запроса
    std::string callee;

    /// epoch время начала установки соединения (ms)
    uint64_t t1;

    /// epoch время закрытия соединения
    uint64_t t2;
};

/// основные свойства объекта хранилища
struct ObjectInfo
{
    /// идентификатор экземпляра объекта
    std::string uid;

    /// идентификатор SOP класса объекта
    std::string sop;

    /// идентификатор синтаксиса представления данных
    std::string xfr;

    /// FS путь до файла объекта
    std::string path;
};

/// структура представления информации о событии получения DICOM объекта
struct ObjectReceiveInfo
{
    /// идентификатор SOP класса объекта
    std::string sop;

    /// идентификатор синтаксиса представления данных
    std::string xfr;

    /// идентификатор канала перадачи данных (в тч сеть) в котором принят объект
    uint64_t cid;

    /// epoch время начала приёма объекта (ms)
    uint64_t t1;

    /// epoch время окончания приёма объекта
    uint64_t t2;

    /// epoch время начала регистрации объекта в хранилище (ms)
    uint64_t t3;

    /// размер данных объекта (байт)
    uint64_t s1;
};

/// структура представления информации о событии посылки DICOM объекта
struct ObjectSendInfo
{
    /// идентификатор синтаксиса представления данных
    std::string xfr;

    /// идентификатор канала перадачи данных (в тч сеть) в котором послан объект
    uint64_t cid;

    /// epoch время начала передачи объекта (ms)
    uint64_t t1;

    /// epoch время окончания передачи объекта
    uint64_t t2;

    /// размер переданных данных объекта (байт)
    uint64_t s1;
};

}
}

class SomiStorageItem
{
public:
    SomiStorageItem() : m_read_only(true), m_last_access(0), m_storage_item_removed(0)
    {
    }
    SomiStorageItem(const SomiStorageItem& that);

    virtual ~SomiStorageItem()
    {
    }

    virtual int rdlock()
    {
        m_read_only = true;
        return 0;
    }
    virtual int wrlock()
    {
        m_read_only = false;
        return 0;
    }
    virtual int tryrdlock()
    {
        return SomiStorageItem::rdlock();
    }
    virtual int trywrlock()
    {
        return SomiStorageItem::wrlock();
    }
    virtual int unlock([[maybe_unused]] bool flushChanges)
    {
        return 0;
    }

    virtual bool isReadOnly()
    {
        return m_read_only;
    }

    int isStorageItemRemoved() const
    {
        return m_storage_item_removed;
    }

    void removeStorageItem()
    {
        m_storage_item_removed = 1;
    }

    uint64_t getLastAccessTime() const
    {
        return m_last_access;
    }

    void updateLastAccessTime();

private:
    bool m_read_only;
    volatile uint64_t m_last_access;
    volatile int m_storage_item_removed;
};

class SomiStorageItemLocker
{
public:
    SomiStorageItemLocker() : m_item(nullptr), m_flushChanges(false)
    {
    }

    SomiStorageItemLocker(SomiStorageItem* item, bool flushChanges, bool wrlock, bool already_locked)
    : m_item(nullptr)
    , m_flushChanges(flushChanges)
    {
        setLock(item, flushChanges, wrlock, already_locked);
    }

    virtual ~SomiStorageItemLocker()
    {
        if (m_item)
        {
            m_item->unlock(m_flushChanges);
        }
    }

    void setLock(SomiStorageItem* item, bool flushChanges, bool wrlock, bool already_locked)
    {
        unlock(m_flushChanges);

        m_item = item;
        m_flushChanges = flushChanges;

        if (m_item && !already_locked)
        {
            if (wrlock)
                m_item->wrlock();
            else
                m_item->rdlock();
        }
    }
    void unlock(bool flushChanges)
    {
        if (m_item)
        {
            m_item->unlock(flushChanges);
        }

        m_item = NULL;
        m_flushChanges = false;
    }

protected:
private:
    SomiStorageItem* m_item;
    bool m_flushChanges;
};

class deImageRouteParams
{
public:
    deImageRouteParams(const std::string& InstanceUID_,
        const std::string& SOPClassUID_,
        const std::string& TransferSyntax_,
        uint64_t priority_)
    : InstanceUID(InstanceUID_)
    , SOPClassUID(SOPClassUID_)
    , TransferSyntax(TransferSyntax_)
    , priority(priority_)
    {
    }

    std::string InstanceUID;
    std::string SOPClassUID;
    std::string TransferSyntax;
    uint64_t priority;

private:
};

class SomiStorageObjectUpdater
{
public:
    virtual OFCondition eraseDicomTag(std::string path) = 0;
    virtual OFCondition modifyDicomTag(std::string path, const std::string& value) = 0;
    virtual OFCondition insertDicomTag(std::string path, const std::string& value) = 0;

    virtual ~SomiStorageObjectUpdater()
    {
    }

private:
protected:
};

class SomiStorageImage
{
public:
    SomiStorageImage()
    {
    }
    SomiStorageImage(const SomiStorageImage& that);
    // конструктор захватывающий индексные данные
    SomiStorageImage(const std::string& SOPInstanceUID, const somi::dsi::node* data);
    // конструктор захватывающий данные DICOM
    SomiStorageImage(const std::string& SOPInstanceUID, const DcmFileFormat* data);

    virtual ~SomiStorageImage();

    virtual void release();

    // возвращает указатель на объект индексных данных, без права обладания
    virtual somi::dsi::node* getDSI() const
    {
        return m_data_dsi.get();
    }

    // возвращает указатель на объект данных DICOM, без права обладания
    virtual DcmFileFormat* getDicom() const
    {
        return m_data_dicom.get();
    }

    virtual const std::string& getPathDSI() const = 0;
    virtual const std::string& getPathDicom() const = 0;

protected:
private:
    std::string m_strSOPInstanceUID;
    std::unique_ptr<DcmFileFormat> m_data_dicom;
    std::unique_ptr<somi::dsi::node> m_data_dsi;
};

class SomiStorageRouteParams
{
public:
    SomiStorageRouteParams(const std::string& uid, const std::string& type)
    : m_uid(uid)
    , m_type(type)
    , m_priority(0)
    , m_delay(0)
    , m_created(0)
    , m_started(0)
    , m_finished(0)
    , m_close_time(0)
    , m_bytes_sent(0)
    , m_time_spent(0)
    , m_objects_sent(0)
    {
    }

    SomiStorageRouteParams(const std::string& type,
        const std::string& uid,
        const somi::net::Address& caller,
        const somi::net::Address& callee,
        unsigned int priority,
        unsigned int delay,
        const std::string& status,
        uint64_t created,
        uint64_t started,
        uint64_t finished,
        uint64_t bytes_sent,
        unsigned int objects_sent,
        unsigned int time_spent)
    : m_uid(uid)
    , m_type(type)
    , m_caller(caller)
    , m_callee(callee)
    , m_priority(priority)
    , m_delay(delay)
    , m_status(status)
    , m_created(created)
    , m_started(started)
    , m_finished(finished)
    , m_close_time(0)
    , m_bytes_sent(bytes_sent)
    , m_time_spent(time_spent)
    , m_objects_sent(objects_sent)
    {
    }

    SomiStorageRouteParams(const SomiStorageRouteParams& that)
    : m_uid(that.m_uid)
    , m_type(that.m_type)
    , m_caller(that.m_caller)
    , m_callee(that.m_callee)
    , m_priority(that.m_priority)
    , m_delay(that.m_delay)
    , m_status(that.m_status)
    , m_created(that.m_created)
    , m_started(that.m_started)
    , m_finished(that.m_finished)
    , m_close_time(that.m_close_time)
    , m_bytes_sent(that.m_bytes_sent)
    , m_time_spent(that.m_time_spent)
    , m_objects_sent(that.m_objects_sent)
    {
    }

    virtual ~SomiStorageRouteParams()
    {
    }

    const std::string& getType() const
    {
        return m_type;
    }
    void setType(const std::string& value)
    {
        m_type = value;
    }

    const std::string& getUid() const
    {
        return m_uid;
    }

    const std::string& getStatus() const
    {
        return m_status;
    }
    void setStatus(const std::string& value)
    {
        m_status = value;
    }

    const somi::net::Address& getCaller() const
    {
        return m_caller;
    }
    void setCaller(const somi::net::Address& value)
    {
        m_caller = value;
    }

    const somi::net::Address& getCallee() const
    {
        return m_callee;
    }
    void setCallee(const somi::net::Address& value)
    {
        m_callee = value;
    }

    unsigned int getPriority() const
    {
        return m_priority;
    }
    void setPriority(unsigned int value)
    {
        m_priority = value;
    }

    unsigned int getRouteDelay() const
    {
        return m_delay;
    }
    void setRouteDelay(unsigned int value)
    {
        m_delay = value;
    }

    uint64_t getCreated() const
    {
        return m_created;
    }
    void setCreated(uint64_t value)
    {
        m_created = value;
    }

    uint64_t getStarted() const
    {
        return m_started;
    }
    void setStarted(uint64_t value)
    {
        m_started = value;
    }

    uint64_t getFinished() const
    {
        return m_finished;
    }
    void setFinished(uint64_t value)
    {
        m_finished = value;
    }

    unsigned int getTimeSpent() const
    {
        return m_time_spent;
    }

    void setTimeSpent(unsigned int value)
    {
        m_time_spent = value;
    }

    unsigned int getObjectsSent() const
    {
        return m_objects_sent;
    }
    void setObjectsSent(unsigned int value)
    {
        m_objects_sent = value;
    }

    uint64_t getBytesSent() const
    {
        return m_bytes_sent;
    }
    void setBytesSent(uint64_t value)
    {
        m_bytes_sent = value;
    }

    uint64_t getCloseTime() const
    {
        return m_close_time;
    }
    void setCloseTime(uint64_t value)
    {
        m_close_time = value;
    }

protected:
private:
    std::string m_uid;
    std::string m_type;
    somi::net::Address m_caller;
    somi::net::Address m_callee;
    unsigned int m_priority;
    unsigned int m_delay;
    std::string m_status;
    uint64_t m_created;
    uint64_t m_started;
    uint64_t m_finished;
    uint64_t m_close_time;
    uint64_t m_bytes_sent;
    unsigned int m_time_spent;
    unsigned int m_objects_sent;
};

class SomiStorageStudy : public SomiStorageItem, public SomiLogger
{
public:
    SomiStorageStudy(std::string uid, std::string def_charset);

    ~SomiStorageStudy() override;

    void setStorage(SomiStorage* storage)
    {
        m_storage = storage;
    }

    SomiStorage* getStorage() const
    {
        return m_storage;
    }

    const std::string& getStorageUid() const;
    const std::string& getStorageName() const;

    virtual std::string getStudyDetails() const = 0;
    virtual const somi::dsi::node* getIndex() const = 0;

    virtual unsigned long getNumImages() const = 0;

    virtual uint64_t getSize() const = 0;

    virtual unsigned int isOnHold() const = 0;

    virtual unsigned int getRouteStatus() const = 0;
    virtual unsigned int updateRouteStatus() = 0;

    virtual unsigned int getCommitStatus() const = 0;

    virtual bool sendStudy(const std::string& logUID,
        const std::string& pathUID,
        const somi::net::Address& address,
        std::optional<unsigned int> priority)
        = 0;

    virtual bool getRoutingInfo(const std::string& pathUid, SomiStorageRouteParams& params) const = 0;
    virtual bool getRoutingInfo(std::list<SomiStorageRouteParams>& params) const = 0;

    virtual bool getConnectionInfo(
        const std::function<void(uint64_t cid, const somi::storage::ConnectionInfo& info)>& reader) const
        = 0;

    virtual bool getObjectReceiveInfo(const std::function<void(const std::string& instanceUID,
            const std::string& seriesUID,
            const std::list<somi::storage::ObjectReceiveInfo>& info)>& reader) const
        = 0;

    virtual bool getListOfImages(std::vector<somi::storage::ObjectInfo>& list) const = 0;

    virtual bool getListOfImages(somi::dsi::node& list, bool onetoone) const = 0;
    virtual bool getListOfSeries(std::set<std::string>& list) const = 0;
    virtual bool getListOfSeriesImages(const std::string& seriesUID, std::vector<somi::storage::ObjectInfo>& list) const = 0;

    virtual unsigned int getNumberOfSeries() const = 0;
    virtual unsigned int getNumberOfSeriesInstances(const std::string& series_uid) const = 0;

    /** get list of available documents
     * @param list - output, a (tree-like) structure defining list of SOP classes and documents transfer syntaxes
     */
    virtual bool getListOfImageSOPClassesAndTransferSyntaxes(
        std::unordered_map<std::string, std::unordered_map<std::string, int>>& list) const
        = 0;

    virtual bool getSeriesData(
        const std::function<void(const std::string& seriesUID, const somi::dsi::node& data)>& reader, bool toUTF8) const
        = 0;

    virtual bool getListOfModalities(std::set<std::string>& list) const = 0;

    virtual bool getListOfModalitiesSeries(std::map<std::string, std::vector<std::string>>& list) const = 0;

    virtual bool getRoutePathImages(
        bool onlyNotRouted, const std::string& routeUid, std::list<deImageRouteParams>& list, bool& hasImages)
        = 0;
    virtual bool getSendPathImages(bool onlyNotSent,
        const std::string& remoteUid,
        const std::string& logUid,
        std::list<deImageRouteParams>& list,
        bool& hasImages)
        = 0;

    virtual bool getSendStatus(const somi::net::Address& calledAddress, std::string& sStatus) = 0;

    virtual bool getLocalAE(somi::net::Address& addr) = 0;
    virtual bool getSourceAE(somi::net::Address& addr, off_t n) = 0;
    virtual bool getSourceCID(uint64_t& cid, off_t n) = 0;

    virtual const std::string& getUID() const
    {
        return m_uid;
    }

    virtual bool removeImage(const std::string& SOPInstanceUID, uint64_t* image_size, uint64_t* dsi_size) = 0;

    virtual OFCondition replaceImage(bool register_duplicate,
        const somi::net::DicomSession& session,
        const std::string& SOPInstanceUID,
        const std::string& fileName,
        DcmFileFormat* dff,
        const somi::list& data_params,
        uint64_t* old_image_size = NULL,
        uint64_t* old_dsi_size = NULL,
        uint64_t* new_image_size = NULL,
        uint64_t* new_dsi_size = NULL)
        = 0;

    virtual std::unique_ptr<SomiStorageImage> allocImage(bool dsi, std::string SOPInstanceUID, bool toUTF8) const = 0;

    // update dicom object dataset by (object) instance uid and functor
    // it does not call functor if instance does not exist
    virtual OFCondition updateObject(
        std::string InstanceUID, const std::function<bool(const DcmDataset& dset, SomiStorageObjectUpdater& updater)>& handler)
        = 0;

    virtual std::string pathObject(const std::string& SOPInstanceUID) const = 0;
    virtual bool hasObject(const std::string& SOPInstanceUID, std::string_view SOPClassUID = std::string_view{}) = 0;

    // filters
    virtual bool applyDelayedFilter(const std::string& refuid) = 0;

    // status
    virtual bool setCompressed(bool value) = 0;
    virtual bool setHold(unsigned int value) = 0;

    virtual bool setComplete() = 0;
    virtual bool resetComplete() = 0;
    virtual bool isComplete() const = 0;
    inline int getCompleteStatus() const
    {
        return isComplete() ? 1 : 0;
    }

    virtual bool getMPPSStatus(const std::string& destUid, std::string& mppsUid, std::string& status) = 0;
    virtual bool setMPPSStatus(const std::string& destUid, const std::string& mppsUid, std::string status) = 0;

    // routing
    // OUT: route_total_time - in seconds
    virtual bool closeRoutePath(const std::string& routeUid, const char* reason) = 0;

    virtual bool closeSendPath(const std::string& remoteUid, const std::string& logUid, const char* reason) = 0;
    virtual bool markImageSent(const somi::net::DicomSession& session,
        const std::string& dest_guid,
        const std::string& image_uid,
        bool sent_okay,
        uint64_t start_time_ms,
        uint64_t end_time_ms,
        uint64_t size,
        const std::string& log_uid,
        const char* status)
        = 0;
    virtual bool updateSendPath(
        const somi::net::DicomSession& session, const std::string& dest_guid, const std::string& log_uid)
        = 0;

    virtual bool isRouted() const = 0;

    // date&time
    virtual OFDateTime getOFDateTimeCreated() const = 0;
    virtual OFDateTime getOFDateTimeModified() const = 0;
    virtual OFDateTime getOFDateTimeLastRouted() const = 0;

    // результат - миллисекунды unix epoch
    virtual uint64_t getDateTimeCreated() const = 0;

    // результат - миллисекунды unix epoch
    virtual uint64_t getDateTimeModified() const = 0;

    // результат - миллисекунды unix epoch
    virtual uint64_t getDateTimeLastRouted() const = 0;

    // результат - миллисекунды unix epoch
    virtual uint64_t getDateTimeCompleted() const = 0;

    // commitment
    virtual bool getListOfNotCommitedImages(
        const std::string& remoteUid, const std::string& logUid, std::list<deImageRouteParams>& list) const
        = 0;
    virtual bool commitStart(const std::string& transactionUid, const std::string& dest_guid, const std::string& log_uid) = 0;
    virtual bool commitFinish(const std::string& transactionUid, Uint16 status) = 0;

    virtual bool commitImage(const std::string& transactionUid, const std::string& image_uid, Uint16 status) = 0;
    virtual bool commitImages(const std::string& transactionUid, somi::list& success, somi::list& fail) = 0;

    // encoding
    virtual std::string getDefaultCharacterSet() const;

    // flush all intermediate changes
    virtual bool flushChanges() = 0;

    virtual void changeIndex() = 0;

protected:
    std::string m_uid;
    SomiStorage* m_storage;

private:
    // encoding
    std::string m_def_charset;
};

class SomiStorageParameters
{
public:
    SomiStorageParameters(StorageType storage_type, SomiLogger* logger, bool validate)
    : m_type(storage_type)
    , m_logger(logger)
    , m_validate(validate)
    {
    }

    StorageType getType() const
    {
        return m_type;
    }

    const std::string& getStatusMessage() const
    {
        return m_status;
    }
    void setStatusMessage(const std::string& status)
    {
        m_status = status;
    }

    const SomiLogger* getLogger() const
    {
        return m_logger;
    }

    bool validate() const
    {
        return m_validate;
    }

protected:
private:
    StorageType m_type;
    std::string m_status;
    SomiLogger* m_logger;
    bool m_validate;
};

class SomiStorage : public SomiLogger
{
public:
    enum deletionStatus
    {
        delSuccessful = 0,
        delUnknown,
        delBusy,
        delFailed
    };

public:
    // default constructor
    SomiStorage(StorageType type)
    : m_type(type)
    , m_unroutedStudyMode(usm_default)
    , m_numWriteRequests{ 0 }
    , m_numReadRequests{ 0 }
    {
    }

    virtual std::string getStatusMessage() const
    {
        return "";
    }

    // close storage
    virtual void close()
    {
    }

    // remove storage, should be atomic
    virtual void remove()
    {
        close();
    }

    const std::string& getName() const
    {
        return m_name;
    }
    const std::string& getUid() const
    {
        return m_uid;
    }

    // return storage type
    StorageType typeOf() const
    {
        return m_type;
    }

    // return false if storage is not active (no license for example) and can't process
    // some requests
    virtual bool isActive() const
    {
        return true;
    }

    // get object read stream
    // in:
    //   studyUid - string, dicom study instance uid
    //   objectUid - string, dicom object instance uid
    // returns:
    //   DcmInputStream *, see dcmtk/dcmdata/dcistrma.h
    //   NULL - stream is not accessible
    // caller is responsible for the stream destroying
    virtual DcmInputStream* getObjectStream(const std::string& studyUid, const std::string& objectUid) const = 0;

    // queue for execution the 'delete study' request
    virtual void askToDeleteStudy(const std::string& studyUid, const std::string& seriesUid, const std::string& objectUid) = 0;

    // queue for execution the 'hold study' request
    virtual void askToHoldStudy(const std::string& studyUid) = 0;

    // queue for execution the 'unhold study' request
    virtual void askToUnholdStudy(const std::string& studyUid) = 0;

    virtual SomiStorageStudy* getStudy(const std::string& SOPInstanceUID, bool wrlock) = 0;

    // try to lock (does not wait) study and delete it
    virtual deletionStatus tryRemoveStudy(const std::string& SOPInstanceUID) = 0;

    // register study and objects in router database
    // atm this is support function we use it for migration
    virtual bool createStudyDbRecord(std::string studyUid) = 0;

    // register hl7 message and objects in router database
    virtual OFCondition addHL7Message(
        const std::string& uid, const somi::net::HL7Session& session, const somi::hl7::Message& msg)
        = 0;
    virtual OFCondition loadHL7Message(const std::string& uid, std::string& msg) = 0;
    virtual OFCondition getHL7Message(const std::string& uid, somi::hl7::Message& msg) = 0;
    virtual OFCondition getHL7MessageMeta(const std::string& uid, somi::net::HL7Session& session) = 0;
    virtual OFCondition updateHL7Message(const std::string& uid, const somi::hl7::Message& msg) = 0;
    virtual OFCondition deleteHL7Message(const std::string& uid) = 0;
    // virtual bool getFilteredHL7Data(const HL7QueryParams& params, Json::Value& json, int& totalCount) = 0;

    virtual bool updateStudyDbRecord(SomiStorageStudy& study, const somi::dsi::node* prev_index = NULL) = 0;
    virtual bool updateStudyDbRouteInfo(SomiStorageStudy& study, const std::string& route_uid, const char* reason) = 0;

    virtual bool setStudyCompressed(const std::string& studyUid, bool value) = 0;
    virtual bool setCompleteStudy(SomiStorageStudy& study) = 0;
    virtual bool setHoldStudy(SomiStorageStudy& study, unsigned int value) = 0;
    virtual bool closeStudyRoutePath(SomiStorageStudy& study, const std::string& routeUid, const char* reason) = 0;

    virtual std::string getIncomingPath() const = 0;
    virtual std::string getWorklistPath() const = 0;

    virtual void getListOfOrders(somi::list& list, bool onetoone = true) = 0;
    virtual void getListOfStudies(somi::list& list, bool onetoone = true) = 0;

    virtual bool saveBadFileForSupportTeam(const std::string& filename, DcmDataset* imageDataSet) = 0;

    virtual OFCondition newObject(const somi::net::DicomSession& session,
        std::unique_ptr<somi::data::object> dataset,
        const somi::list& data_params,
        bool* isNewImage = nullptr,
        bool* isNewStudy = nullptr,
        std::string* objStudyUID = nullptr,
        std::string* objDescription = nullptr)
        = 0;

    virtual OFCondition replaceImage(bool register_duplicate,
        const somi::net::DicomSession& session,
        const std::string& studyUid,
        const std::string& imageUid,
        const std::string& fileName,
        DcmFileFormat* dff,
        const somi::list& data_params)
        = 0;

    virtual OFCondition replaceImage(bool register_duplicate,
        const somi::net::DicomSession& session,
        SomiStorageStudy* pStudy,
        const std::string& imageUid,
        const std::string& fileName,
        DcmFileFormat* dff,
        const somi::list& data_params)
        = 0;

    virtual std::string findObjectStudy(std::string SOPInstanceUID) = 0;

    virtual std::string findSeriesStudy(const std::string& SOPInstanceUID) = 0;

    virtual bool isStudyExists(const std::string& SOPInstanceUID) = 0;

    // storage size and limits
    virtual uint64_t getSize() const = 0;

    virtual uint64_t getQuotaSize() const = 0;
    virtual void setQuotaSize(uint64_t value) = 0;

    virtual uint64_t getQuotaHeadroomSize() const = 0;
    virtual void setQuotaHeadroomSize(uint64_t value) = 0;

    virtual unsigned long getQuotaNumStudies() const = 0;
    virtual void setQuotaNumStudies(unsigned long num) = 0;

    virtual bool getOverwriteImages() const = 0;
    virtual void setOverwriteImages(bool value) = 0;

    virtual bool getOverwriteStudies() const = 0;
    virtual void setOverwriteStudies(bool value) = 0;

    virtual unsigned int getStudyMaxLiveTime() const = 0;
    virtual void setStudyMaxLiveTime(unsigned int value) = 0;

    virtual unsigned int getOrderMaxLiveTime() const = 0;
    virtual void setOrderMaxLiveTime(unsigned int value) = 0;

    virtual unsigned int getHL7MaxLiveTime() const = 0;
    virtual void setHL7MaxLiveTime(unsigned int value) = 0;

    enum_storageUnroutedStudyMode getUnroutedStudyMode() const
    {
        return m_unroutedStudyMode;
    }

    void setUnroutedStudyMode(enum_storageUnroutedStudyMode value)
    {
        m_unroutedStudyMode = value;
    }

    virtual unsigned long getNumImages(void) const = 0;

    virtual unsigned long getNumStudies(void) const = 0;

    virtual unsigned long getNumHL7() const = 0;

    uint64_t getNumReadRequests() const
    {
        return m_numReadRequests.load(std::memory_order_relaxed);
    }

    uint64_t updateNumReadRequests(uint64_t value)
    {
        return m_numReadRequests.fetch_add(value, std::memory_order_relaxed);
    }

    uint64_t getNumWriteRequests() const
    {
        return m_numWriteRequests.load(std::memory_order_relaxed);
    }

    uint64_t updateNumWriteRequests(uint64_t value)
    {
        return m_numWriteRequests.fetch_add(value, std::memory_order_relaxed);
    }

    // return true if storage is able to write data
    // false if no free space of something else
    virtual bool canStore() const = 0;

    virtual bool cfind(const deDicomQuery& qp,
        DB_QUERY_CLASS root,
        DE_QUERY_LEVEL level,
        const somi::dsi::node& obj,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched)
        = 0;

    // UPS
    virtual bool cfind_worklist(const deDicomQuery& qp,
        const somi::dsi::node& obj,
        std::list<std::pair<std::string, std::string>>& result,
        bool& sorted,
        bool& matched)
        = 0;
    virtual OFCondition createUPS(
        const somi::net::DicomSession& session, const std::string& SOPInstanceUID, const somi::dsi::node& obj)
        = 0;
    virtual OFCondition updateUPS(
        const somi::net::DicomSession& session, const std::string& SOPInstanceUID, const somi::dsi::node& obj)
        = 0;
    virtual OFCondition retrieveUPS(
        const somi::net::DicomSession& session, const std::string& SOPInstanceUID, somi::dsi::node& result)
        = 0;
    virtual OFCondition deleteUPS(const somi::net::DicomSession& session, const std::string& SOPInstanceUID) = 0;

    // cancellUPS etc
protected:
    std::string m_name;
    std::string m_uid;

private:
    volatile StorageType m_type;

    // auto-delete bahaviour for unrouted studies
    volatile enum_storageUnroutedStudyMode m_unroutedStudyMode;

    // количество запросов на изменение данных
    std::atomic<uint64_t> m_numWriteRequests;
    // количество запросов на чтение данных
    std::atomic<uint64_t> m_numReadRequests;
};

#endif