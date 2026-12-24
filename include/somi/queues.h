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

#ifndef NSSOMI_DICOM_ROUTING_QUEUES_H
#define NSSOMI_DICOM_ROUTING_QUEUES_H

#include <somi/parallel/worker.h>
#include <somi/net/address.h>
#include <somi/logfactory.h>

#include <vector>
#include <map>
#include <unordered_map>
#include <optional>

class SomiLogStorage;

#define INTERVAL_CHECK_ROUTED_STUDIES 1 * 60

#ifdef _ROUTE_STRESS_TESTING_
#define INTERVAL_ROUTED_TIMEOUT 1 * 60
#else
#define INTERVAL_ROUTED_TIMEOUT 5 * 60
#endif

#define INTERVAL_CHECK_EXPIRED_STUDIES 5 * 60
#define INTERVAL_CHECK_PENALTIES 2 * 60

#define INTERVAL_DUMP_QUEUE 30

#define ROUTING_ABSOLUTE_MAX_SENDERS 100

#define ROUTE_STATUS_SIZE_FLUSH_THRESHOLD 50
#define ROUTE_STATUS_TIME_FLUSH_THRESHOLD 30

#define ROUTING_SWITCH_CHANNEL_BACK_INTERVAL 5 * 60

#define ROUTE_QUEUE_STATUS_TABLE_UPDATE_INTERVAL 5

namespace somi
{
namespace dicom
{

enum QW_WORK_STATUS
{
    QWS_FINISHED = 0,
    QWS_PARTIALLYFINISHED,
    QWS_NOROUTETOHOST,
    QWS_WRONGPARAMS,
    QWS_CANTCREATEASSOC,
    QWS_CANTREQUESTASSOC,
    QWS_TIMEOUT,
    QWS_DATANOTFOUND,
    QWS_TRANSFERFAILED,
    QWS_CANCELLED,
    QWS_ONPAUSE,
    QWS_WAITING,
    QWS_UNKNOWN
};

enum QueueItemStatus
{
    qisWaiting = 0,
    qisSending = 1,
    qisDeleting = 2,
    qisAdding = 3,
    qisPaused = 4,
    qisCancelled = 5
};

// Queue item support class
class QueueItem : public SomiLogger
{
public:
    QueueItem(unsigned long index,
        std::optional<unsigned int> priority,
        const std::string& storageName,
        const std::string& storageUid,
        const std::string& studyUid,
        const std::string& seriesUid,
        const std::string& objectUid,
        const char* studyDetails,
        unsigned long num_images,
        bool isComplete,
        const std::string& routeUid,
        uint64_t delayTime,
        const std::string& remoteUid,
        const std::string& logUid);

    ~QueueItem() override;

    bool update(const QueueItem& src);

    unsigned long getIndex() const
    {
        return m_index;
    }

    void setIndex(unsigned long value)
    {
        m_index = value;
    }

    const std::string& getStudyUid() const
    {
        return m_studyUid;
    }

    const std::string& getSeriesUid() const
    {
        return m_seriesUid;
    }

    const std::string& getObjectUid() const
    {
        return m_objectUid;
    }

    const std::string& getStudyDetails() const
    {
        return m_studyDetails;
    }

    const std::string& getStorageUid() const
    {
        return m_storageUid;
    }

    const std::string& getStorageName() const
    {
        return m_storageName;
    }
    /*
        const std::string& getRouteUid() const {
            return m_routeUid;
        }
    */
    const std::string& getDestinationUid() const
    {
        return m_routeUid.length() ? m_routeUid : m_remoteUid;
    }

    unsigned long getRouteIndex() const
    {
        return m_routeIndex;
    }
    /*
        const std::string& getRemoteUid() const {
            return m_remoteUid;
        }
    */
    unsigned long getRemoteIndex() const
    {
        return m_remoteIndex;
    }

    const std::string& getHashUid() const
    {
        return m_hashUid;
    }

    uint64_t getDelayTime() const
    {
        return m_delayTime;
    }

    void setDelayTime(uint64_t value)
    {
        m_delayTime = value;
    }

    bool isActive() const
    {
        return m_active;
    }

    void setActive(bool value)
    {
        m_active = value;
    }

    QueueItemStatus getStatus() const
    {
        return m_status;
    }

    void setStatus(QueueItemStatus status)
    {
        if (m_status != qisCancelled)
            m_status = status;
    }

    bool isFirstAttempt() const
    {
        return m_first_attempt;
    }

    void setFirstAttempt(bool value)
    {
        m_first_attempt = value;
    }

    bool isComplete() const
    {
        return m_complete;
    }

    void setComplete(bool value)
    {
        m_complete = value;
    }

    uint64_t getExpirationDate() const;

    uint64_t getTimeAdded() const
    {
        return m_added;
    }

    void setTimeAdded(uint64_t value)
    {
        m_added = value;
    }

    void setTimeReleased(uint64_t value)
    {
        m_released = value;
    }

    uint64_t getTimeReleased() const
    {
        return m_released;
    }

    void updateLastChangeTime();

    uint64_t getLastChangeTime() const
    {
        return m_last_change_time;
    }

    uint64_t getLastAttemptTime() const
    {
        return m_last_attempt;
    }

    void setLastAttemptTime(uint64_t value = 0);

    void resetLastAttemptTime()
    {
        m_last_attempt = 0;
    }

    unsigned int getNumAttempts() const
    {
        return m_num_attempts;
    }

    void setNumImages(unsigned long value)
    {
        m_num_images = value;
    }

    unsigned long getNumImages() const
    {
        return m_num_images;
    }

    void setNumSentImages(unsigned long value)
    {
        m_num_sent_images = value;
    }

    unsigned long getNumSentImages() const
    {
        return m_num_sent_images;
    }

    uint64_t getBytesSent() const
    {
        return m_bytes_sent;
    }

    void setBytesSent(uint64_t value)
    {
        m_bytes_sent = value;
    }

    uint64_t getBytesOriginated() const
    {
        return m_bytes_originated;
    }

    void setBytesOriginated(uint64_t value)
    {
        m_bytes_originated = value;
    }

    void setTransferSpeed(unsigned int value)
    {
        m_transfer_speed = value;
    }

    unsigned int getTransferSpeed() const
    {
        return m_transfer_speed;
    }

    const std::string& getDestination() const
    {
        return m_destination;
    }

    const somi::net::Address& getDestinationAddress() const
    {
        return m_destination_address;
    }

    void setStudyStatisticsUpdated(bool value)
    {
        m_studyStatisticsUpdated = value;
    }

    bool getStudyStatisticsUpdated() const
    {
        return m_studyStatisticsUpdated;
    }

    bool getIsRouting() const
    {
        return m_isRouting;
    }

    inline unsigned int getPriority() const
    {
        return m_priority;
    }

    inline double getPenalty() const
    {
        return m_penalty;
    }

    inline void setPenalty(double value)
    {
        m_penalty = value;
    }

    void setPriority(unsigned int value)
    {
        m_priority = (value > 99) ? 0 : value;
    }

    const std::string& getLogUid() const
    {
        return m_logUid;
    }

    bool isOnPause() const
    {
        return m_paused;
    }

    bool isCancelled() const
    {
        return m_cancelled;
    }

    void pause()
    {
        if (m_status != qisSending)
            m_status = qisPaused;

        m_paused = true;
    }

    void resume()
    {
        if (m_status != qisSending)
            m_status = qisWaiting;

        m_paused = false;
    }

    void cancel()
    {
        if (m_status != qisSending)
            m_status = qisCancelled;

        m_cancelled = true;
    }

    void set_destination(int new_destination);
    void set_priority(unsigned int new_priority);

private:
    // the routing task snmp index
    unsigned long m_index;
    // study uid
    std::string m_studyUid;
    std::string m_seriesUid;
    std::string m_objectUid;
    std::string m_studyDetails;
    // study storage name
    std::string m_storageName;
    // study storage uid
    std::string m_storageUid;
    // routing path uid
    std::string m_routeUid;
    unsigned long m_routeIndex;
    std::string m_remoteUid;
    unsigned long m_remoteIndex;
    std::string m_destination;
    somi::net::Address m_destination_address;
    // study hash string [STORAGEUID_STUDYUID]
    std::string m_hashUid;
    // task priority
    unsigned int m_priority;
    // task penalty
    double m_penalty;
    // time when start (scheduled or delayed routing)
    uint64_t m_delayTime;
    bool m_active, m_complete;
    QueueItemStatus m_status;
    volatile unsigned long m_num_images, m_num_sent_images;
    volatile uint64_t m_bytes_sent, m_bytes_originated;
    // is it first routing attempt for this task ?
    bool m_first_attempt;
    // time of last study modification (last image)
    uint64_t m_last_change_time;
    // time when study was added to queue
    uint64_t m_added;
    // time when study was release from delay (delayed filters for example)
    uint64_t m_released;
    // time of last attempt
    uint64_t m_last_attempt;
    unsigned int m_num_attempts;
    unsigned int m_transfer_speed;
    bool m_studyStatisticsUpdated;
    // true if this item inserted by routing engine, false if by operator
    bool m_isRouting;

    std::string m_logUid;

    volatile bool m_cancelled;
    volatile bool m_paused;
};

class QueueStatusItem
{
public:
    QueueStatusItem(const QueueItem& item)
    : m_status(item.getStatus())
    , m_storageName(item.getStorageName())
    , m_studyUid(item.getStudyUid())
    , m_seriesUid(item.getSeriesUid())
    , m_objectUid(item.getObjectUid())
    , m_destination(item.getDestination())
    , m_studyDetails(item.getStudyDetails())
    , m_destination_address(item.getDestinationAddress())
    , m_bytes_sent(item.getBytesSent())
    , m_bytes_originated(item.getBytesOriginated())
    , m_priority(item.getPriority())
    , m_index(item.getIndex())
    , m_routeIndex(item.getRouteIndex())
    , m_remoteIndex(item.getRemoteIndex())
    , m_num_images(item.getNumImages())
    , m_num_sent_images(item.getNumSentImages())
    , m_transfer_speed(item.getTransferSpeed())
    , m_num_attempts(item.getNumAttempts())
    , m_time_added(item.getTimeAdded())
    , m_expiration_time(item.getExpirationDate())
    , m_last_attempt_time(item.getLastAttemptTime())
    , m_penalty(item.getPenalty())
    {
    }

    QueueStatusItem(const QueueStatusItem& that)
    : m_status(that.m_status)
    , m_storageName(that.m_storageName)
    , m_studyUid(that.m_studyUid)
    , m_seriesUid(that.m_seriesUid)
    , m_objectUid(that.m_objectUid)
    , m_destination(that.m_destination)
    , m_studyDetails(that.m_studyDetails)
    , m_destination_address(that.m_destination_address)
    , m_bytes_sent(that.m_bytes_sent)
    , m_bytes_originated(that.m_bytes_originated)
    , m_priority(that.m_priority)
    , m_index(that.m_index)
    , m_routeIndex(that.m_routeIndex)
    , m_remoteIndex(that.m_remoteIndex)
    , m_num_images(that.m_num_images)
    , m_num_sent_images(that.m_num_sent_images)
    , m_transfer_speed(that.m_transfer_speed)
    , m_num_attempts(that.m_num_attempts)
    , m_time_added(that.m_time_added)
    , m_expiration_time(that.m_expiration_time)
    , m_last_attempt_time(that.m_last_attempt_time)
    , m_penalty(that.m_penalty)
    {
    }

    QueueStatusItem& operator=(const QueueStatusItem&) = default;

    unsigned long getIndex() const
    {
        return m_index;
    }
    unsigned long getRouteIndex() const
    {
        return m_routeIndex;
    }
    unsigned long getRemoteIndex() const
    {
        return m_remoteIndex;
    }
    const std::string& getStorageName() const
    {
        return m_storageName;
    }
    const std::string& getStudyUid() const
    {
        return m_studyUid;
    }
    const std::string& getSeriesUid() const
    {
        return m_seriesUid;
    }
    const std::string& getObjectUid() const
    {
        return m_objectUid;
    }
    unsigned int getPriority() const
    {
        return m_priority;
    }
    const std::string& getDestination() const
    {
        return m_destination;
    }
    const somi::net::Address& getDestinationAddress() const
    {
        return m_destination_address;
    }
    QueueItemStatus getStatus() const
    {
        return m_status;
    }
    const std::string& getStudyDetails() const
    {
        return m_studyDetails;
    }

    unsigned long getNumImages() const
    {
        return m_num_images;
    }
    unsigned long getNumSentImages() const
    {
        return m_num_sent_images;
    }
    uint64_t getBytesSent() const
    {
        return m_bytes_sent;
    }
    uint64_t getBytesOriginated() const
    {
        return m_bytes_originated;
    }
    unsigned long getTransferSpeed() const
    {
        return m_transfer_speed;
    }
    unsigned long getNumAttempts() const
    {
        return m_num_attempts;
    }

    uint64_t getTimeAdded() const
    {
        return m_time_added;
    }
    uint64_t getLastAttemptTime() const
    {
        return m_last_attempt_time;
    }
    uint64_t getExpirationDate() const
    {
        return m_expiration_time;
    }
    double getPenalty() const
    {
        return m_penalty;
    }

protected:
private:
    QueueItemStatus m_status;
    std::string m_storageName, m_studyUid, m_seriesUid, m_objectUid, m_destination, m_studyDetails;
    somi::net::Address m_destination_address;
    uint64_t m_bytes_sent, m_bytes_originated;
    unsigned int m_priority;
    unsigned long m_index, m_routeIndex, m_remoteIndex;
    unsigned long m_num_images, m_num_sent_images, m_transfer_speed, m_num_attempts;
    uint64_t m_time_added, m_expiration_time;
    uint64_t m_last_attempt_time;
    double m_penalty;
};

class QueuePathStatusItem
{
public:
    QueuePathStatusItem(unsigned long index,
        unsigned long routeIndex,
        unsigned long sendIndex,
        somi::net::Address dstAddress,
        const std::string& penalty,
        unsigned int queueSize)
    : m_index(index)
    , m_dstAddress(dstAddress)
    , m_penalty(penalty)
    , m_routeIndex(routeIndex)
    , m_sendIndex(sendIndex)
    , m_queueSize(queueSize)
    {
    }

    QueuePathStatusItem(const QueuePathStatusItem& that)
    : m_index(that.m_index)
    , m_dstAddress(that.m_dstAddress)
    , m_penalty(that.m_penalty)
    , m_routeIndex(that.m_routeIndex)
    , m_sendIndex(that.m_sendIndex)
    , m_queueSize(that.m_queueSize)
    {
    }

    unsigned long getIndex() const
    {
        return m_index;
    }
    unsigned long getRouteIndex() const
    {
        return m_routeIndex;
    }
    unsigned long getSendIndex() const
    {
        return m_sendIndex;
    }
    const somi::net::Address& getDstAddress() const
    {
        return m_dstAddress;
    }
    const std::string& getPenalty() const
    {
        return m_penalty;
    }
    size_t getQueueSize() const
    {
        return m_queueSize;
    }
    void incQueueSize(unsigned int value)
    {
        m_queueSize += value;
    }

protected:
private:
    unsigned long m_index;
    somi::net::Address m_dstAddress;
    std::string m_penalty;
    unsigned long m_routeIndex, m_sendIndex;
    size_t m_queueSize;
};

class QueueDestinationEvent
{
public:
    QueueDestinationEvent(int channel, bool good);

    uint64_t time() const
    {
        return m_timestamp;
    }

    bool good() const
    {
        return m_good;
    }

    int channel() const
    {
        return m_channel;
    }

protected:
private:
    bool m_good;
    uint64_t m_timestamp;
    int m_channel;
};

class QueueDestination : public SomiLogger
{
public:
    QueueDestination(const std::string& uid, int max_senders = -1);

    ~QueueDestination() override
    {
    }

    const std::string& getUID() const
    {
        return m_uid;
    }

    int getMaxSenders() const
    {
        return m_maxSenders;
    }

    void setMaxSenders(int value)
    {
        m_maxSenders = value;
    }

    void getPenalties();
    double getPenalty();
    void getPenalty(QueueItem& p);
    void reset();

    void report(int channel, bool good);

    // get difference between "last known penalty" and current state
    double getPenaltyTransition();

    int getActiveChannel() const
    {
        return m_channel;
    }
    int getWorkerChannel();
    void setActiveChannel(int channel);

    std::unordered_map<std::string, QueueItem*> items;

protected:
    // remove obsolete events
    void update();
    double penaltyLevel1() const;

private:
    std::string m_uid;
    int m_maxSenders;
    double m_penalty, m_last_known_penalty;
    unsigned int m_timeout;
    bool m_had_events;
    uint64_t m_last_penalty_check, m_last_channel_switch;
    std::list<QueueDestinationEvent> m_events;
    int m_channel;
};

class QueueWorker : public somi::parallel::worker, public SomiLogger
{
public:
    QueueWorker(uint64_t worker_id, std::unique_ptr<QueueItem> ptr, int channel = -1);

    ~QueueWorker() override;

    QW_WORK_STATUS getWorkStatus() const
    {
        return m_status;
    }

    const char* getWorkStatusStr() const;

    void getWorkerInfo(uint64_t& sentBytes, uint64_t& spentMs) const
    {
        sentBytes = m_sentBytes;
        spentMs = m_spentMilliseconds;
    }

    std::unique_ptr<QueueItem>& getQueueItemPtr()
    {
        return m_queue_item_ptr;
    }

    const std::unique_ptr<QueueItem>& getQueueItemPtrConst() const
    {
        return m_queue_item_ptr;
    }

    int getChannel() const
    {
        return m_channel;
    }

protected:
    unsigned int m_timeout;
    int m_channel;
    QW_WORK_STATUS m_status;
    std::unique_ptr<QueueItem> m_queue_item_ptr;

    void updateLinkInfo(uint64_t sentBytes, uint64_t originatedBytes, uint64_t spentTime);
    void setLinkInfo(uint64_t sentBytes, uint64_t originatedBytes, uint64_t spentTime);

private:
    volatile uint64_t m_sentBytes;
    volatile uint64_t m_originatedBytes;
    volatile uint64_t m_spentMilliseconds;

    void run() override final;
};

class RoutingQueue : public somi::parallel::activemanager, public SomiLogger
{
public:
    RoutingQueue(unsigned int max_workers);

    ~RoutingQueue() override;

    bool queueRoute(uint64_t added,
        uint64_t released,
        std::optional<unsigned int> priority,
        const std::string& storageName,
        const std::string& storageUid,
        const std::string& studyUid,
        const std::string& seriesUid,
        const std::string& objectUid,
        const char* studyDetails,
        unsigned long num_images,
        bool isComplete,
        const std::string& routeUid,
        uint64_t delayTime);

    bool queueSend(uint64_t added,
        uint64_t released,
        std::optional<unsigned int> priority,
        const std::string& storageName,
        const std::string& storageUid,
        const std::string& studyUid,
        const std::string& seriesUid,
        const std::string& objectUid,
        const char* studyDetails,
        unsigned long num_images,
        bool isComplete,
        const std::string& remoteUid,
        const std::string& logUid,
        uint64_t delayTime);

    void updateStudy(const std::string& storageName,
        const std::string& storageUid,
        const std::string& studyUid,
        const std::string& seriesUid,
        const std::string& objectUid,
        bool complete);

    void cancelRoute(unsigned long rqIndex);

    void pauseRoute(unsigned long rqIndex);

    void resumeRoute(unsigned long rqIndex);

    void set_priority(unsigned long rqIndex, unsigned int new_priority);

    void set_destination(unsigned long rqIndex, int new_destination);

    void getStatusTable(std::vector<QueueStatusItem>& list) const;

    void getPathStatusTable(std::vector<QueuePathStatusItem>& list) const;

    size_t getQueueSize() const;

    static unsigned int getMaxSenders();

    static unsigned int getTimeToExpire();

    static unsigned int getFirstAttemptDelay();

    static unsigned int getNextAttemptDelay();

    static unsigned int getCheckRoutedInterval();

protected:
    bool addStudy(std::unique_ptr<QueueItem> study);
    bool removeStudy(const QueueItem& study);
    bool backStudy(std::unique_ptr<QueueItem> study);
    bool addSentStudy(std::unique_ptr<QueueItem> study);
    int getDestinationMaxSenders(std::string uid) const;

private:
    mutable std::shared_mutex m_theStatusMutex;
    std::mutex m_incomingMutex;
    std::list<std::unique_ptr<QueueItem>> m_incomings;
    std::vector<std::unique_ptr<QueueItem>> m_tasks;
    std::map<unsigned long, QueueItem*> m_indexed_tasks;
    std::vector<QueueStatusItem> m_status_table;

    std::unordered_map<std::string, std::unique_ptr<QueueDestination>> m_destinations;
    std::unordered_map<std::string, std::unordered_map<std::string, std::unique_ptr<QueueItem>>> m_sent_studies;

    uint64_t m_lastCheckSentStudies;
    uint64_t m_lastCheckExpiredStudies;
    uint64_t m_lastCheckPenalties;
    uint64_t m_lastDump;
    uint64_t m_nextCheckMaxSenders;
    uint64_t m_nextUpdateStatusTable;

    bool m_has_cancelled_items;

    // требует блокировки на запись
    void takeDataFromCompletedTasks();

    // требует блокировки на запись
    bool checkSentStudies();

    // требует блокировки на запись
    bool checkExpiredStudies();

    // требует блокировки на запись
    bool checkCancelledStudies();

    // требует блокировки на запись
    bool checkPenalties();

    // требует блокировки на запись
    bool updateDestinationsMaxSenders();

    // не требует предварительной блокировки
    void updateStatusTable();

    // требует блокировки на запись
    void dumpQueue();

private:
    void makeTaskIndex(QueueItem& task) const;

    void manage() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t) override final;
};

}
}
#endif