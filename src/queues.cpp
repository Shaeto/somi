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

#include <math.h>
#include <somi/globals.h>
#include <somi/error.h>
#include <somi/queues.h>
#include <somi/utils/utils.h>
#include <somi/aes.h>
#include <somi/remoteaes.h>
#include <somi/localaes.h>
#include <somi/routes.h>
#include <somi/storages.h>
#include <somi/data/keyvalues.h>
#include <somi/dicom/scu.h>
#include <somi/messenger.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dicom.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <inttypes.h>
#include <stdio.h>
#include <sys/types.h>
#include <time.h>
#include <somi/global_logfactory.h>
#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/properties/aeremoteentry.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/index.h>
#include <somi/properties/scalars.h>
#include <somi/net/statistic.h>
#include <somi/storagebase.h>
#include <somi/utils/list.h>
#include <somi/worker.h>
#include <memory>
#include <map>
#include <algorithm>
#include <fstream>
#include <functional>
#include <iterator>
#include <list>
#include <mutex>
#include <set>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class DcmDataset;

namespace somi
{
namespace dicom
{

QueueDestinationEvent::QueueDestinationEvent(int channel, bool good)
{
    m_good = good;
    m_channel = channel;
    m_timestamp = getUpTimeSeconds();
}

QueueDestination::QueueDestination(const std::string& uid, int max_senders)
: m_uid(uid)
, m_maxSenders(max_senders)
, m_penalty(0)
, m_last_known_penalty(0)
, m_timeout(5 * 60)
, m_had_events(false)
, m_last_penalty_check(0)
, m_last_channel_switch(0)
, m_channel(0)
{
}

void QueueDestination::setActiveChannel(int channel)
{
    m_channel = channel;
    m_last_channel_switch = getUpTimeSeconds();
}

int QueueDestination::getWorkerChannel()
{
    if (m_channel > 0)
    {
        uint64_t now = getUpTimeSeconds();

        if ((now - m_last_channel_switch) >= ROUTING_SWITCH_CHANNEL_BACK_INTERVAL)
        {
            m_last_channel_switch = now;
            return 0;
        }
    }

    return -1;
}

// queue destination parameters
void QueueDestination::report(int channel, bool good)
{
    if (channel >= 0 && channel < m_channel)
    {
#if 0
        deRouteEntry *routeEntry = getRouteManager()->getRecord(getUID(), true);
        if (routeEntry)
        {
            if (routeEntry->switchChannel(channel))
            {
                _somiVLOG_WARN("Route path [%s, %d] confirmed switch to %s channel [%s], for now we can reset penalty", getUID().c_str(), routeEntry->get_routeIndex(),
                             routeEntry->getActiveChannel() ? "backup" : "main", routeEntry->get_channelDstAddress().toString().c_str());
                reset();
                setActiveChannel(routeEntry->getActiveChannel());
            }
            routeEntry->wrunlock();
        }
#endif
    }

    m_events.emplace_back(channel, good);
    update();
}

// reset penalty state to 0
void QueueDestination::reset()
{
    m_had_events = false;
    m_penalty = m_last_known_penalty = 0;
}

// remove obsolete events
void QueueDestination::update()
{
    // keep only events for last m_timeout seconds
    uint64_t uptime = getUpTimeSeconds();

    for (auto it = m_events.begin(); it != m_events.end();)
    {
        if ((uptime - it->time()) <= m_timeout)
            break;

        // set signal that we reached timeout at least once
        m_had_events = true;
        it = m_events.erase(it);
    }
}

double QueueDestination::penaltyLevel1() const
{
    int good = 0, bad = 0;

    // did we remove obsolete events ? no ? return default penalty
    if (!m_had_events)
    {
        return 0;
    }

    uint64_t uptime = getUpTimeSeconds();

    for (auto it = m_events.rbegin(); it != m_events.rend(); it++)
    {
        uint64_t t = it->time();
        int channel = it->channel();

        if ((uptime - t) > m_timeout)
            break;

        if (channel < 0 || channel == m_channel)
        {
            if (it->good())
            {
                good++;
                // even one good thing is good
                break;
            }
            else
            {
                bad++;
            }
        }
    }

    if (good)
        return 0;

    if (bad)
        return 1.0;

    return 0;
}

double QueueDestination::getPenalty()
{
    // recalculate the destination penalty every TIMEOUT sec, speedup !
    uint64_t uptime = getUpTimeSeconds();
    if ((uptime - m_last_penalty_check) > 10)
    {
        update();

        m_penalty = penaltyLevel1();

        m_last_penalty_check = uptime;
    }
    return m_penalty;
}

double QueueDestination::getPenaltyTransition()
{
    double penalty = getPenalty();
    double transition = penalty - m_last_known_penalty;
    m_last_known_penalty = penalty;

    return transition;
}

void QueueDestination::getPenalty(QueueItem& p)
{
    p.setPenalty(getPenalty());
}

// set penalty for all linked tasks
void QueueDestination::getPenalties()
{
    auto it = items.begin();
    while (it != items.end())
    {
        getPenalty(*it->second);
        it++;
    }
}

// queue task parameters
#define MAKE_STUDY_QUEUE_HASH(res, storageUid, studyUid, seriesUid, objectUid) \
    {                                                                          \
        res = storageUid + "_" + studyUid;                                     \
        if (seriesUid.length())                                                \
        {                                                                      \
            res += "_" + seriesUid;                                            \
        };                                                                     \
        if (objectUid.length())                                                \
        {                                                                      \
            res += "_" + objectUid;                                            \
        }                                                                      \
    }

QueueItem::QueueItem(unsigned long index,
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
    const std::string& logUid)
: m_index(index)
, m_studyUid(studyUid)
, m_seriesUid(seriesUid)
, m_objectUid(objectUid)
, m_storageName(storageName)
, m_storageUid(storageUid)
, m_delayTime(delayTime)
{
    std::shared_ptr<SomiStorage> storage;

    if (routeUid.length())
        m_routeUid = routeUid;
    if (remoteUid.length())
        m_remoteUid = remoteUid;

    m_cancelled = false;
    m_paused = false;
    m_complete = isComplete;
    MAKE_STUDY_QUEUE_HASH(m_hashUid, storageUid, studyUid, seriesUid, objectUid);
    m_first_attempt = true;
    m_last_change_time = getUpTimeSeconds();
    m_last_attempt = 0;
    m_active = true;
    m_num_images = num_images;
    m_num_sent_images = 0;
    m_bytes_sent = 0;
    m_bytes_originated = 0;
    m_added = 0;
    m_released = 0;
    m_routeIndex = 0;
    m_remoteIndex = 0;
    m_transfer_speed = 0;
    m_priority = (priority.has_value() && priority.value() < 100) ? priority.value() : 99;
    m_penalty = 0;
    m_studyStatisticsUpdated = false;
    m_isRouting = false;

    if (m_routeUid.length())
    {
        m_isRouting = true;
        if (!getRouteManager()->getEntry(m_routeUid,
                [this, &priority](const auto& entry_index, const auto& entry)
                {
                    m_routeIndex = entry_index;
                    if (entry.dstAddress.size())
                    {
                        m_destination_address = entry.dstAddress[0];
                        m_destination = m_destination_address.toString();
                    }

                    if (!priority.has_value())
                    {
                        if (entry.priority >= 0 && entry.priority <= 99)
                        {
                            m_priority = entry.priority;
                        }
                    }
                }))
        {
            m_routeIndex = 0;
            m_destination = "Unknown";
            _somiVLOG_ERR("Can't get route entry #%s", m_routeUid.c_str());
        }
    }
    else if (m_remoteUid.length())
    {
        if (!getAES()->getRemoteAEManager()->getEntry(m_remoteUid,
                [this](const auto& entry_index, const auto& entry)
                {
                    m_remoteIndex = entry_index;
                    m_destination = entry.address.toString();
                    m_destination_address = entry.address;
                }))
        {
            m_remoteIndex = 0;
            m_destination = "Unknown";
            _somiVLOG_ERR("Can't get remote entry #%s", m_remoteUid.c_str());
        }
    }

    if (!m_storageName.length())
    {
        storage = getStorageManager()->getStorageByUID(m_storageUid);
        if (storage)
        {
            m_storageName = storage->getName();
        }
        else
        {
            m_storageName = "__UNKNOWN__";
            _somiVLOG_ERR("Can't get storage entry #%s", m_storageUid.c_str());
        }
    }

    if (studyDetails)
    {
        m_studyDetails = studyDetails;
    }

    if (logUid.length())
    {
        m_logUid = logUid;
    }
    m_status = qisWaiting;
    m_num_attempts = 0;
}

void QueueItem::set_priority(unsigned int new_priority)
{
    if (new_priority < 100)
    {
        // change task priority
        m_priority = new_priority;
    }
}

void QueueItem::set_destination(int new_destination)
{
    if (new_destination > 0)
    {
        // change the destination here
    }
}

bool QueueItem::update(const QueueItem& src)
{
    bool changed = false;

    updateLastChangeTime();

    uint64_t added = src.getTimeAdded();

    if (added > m_added)
    {
        m_added = added;
    }

    // update study delay
    uint64_t delayTime = src.getDelayTime();
    uint64_t prev_delay_time = getDelayTime();

    // обновляем время отложенной маршрутизации
    // если она была до этого задана и еще не успела истечь
    if (prev_delay_time && prev_delay_time > getTimeMilliseconds())
    {
        setDelayTime(delayTime);
        if (delayTime != prev_delay_time)
            changed = true;
    }
    // update study details string
    if (m_studyDetails != src.m_studyDetails)
    {
        m_studyDetails = src.m_studyDetails;
        changed = true;
    }

    if (src.getTimeReleased() > m_released)
    {
        m_released = src.getTimeReleased();
    }

    if (src.getNumImages() > getNumImages())
    {
        setNumImages(src.getNumImages());
    }

    return changed;
}

void QueueItem::updateLastChangeTime()
{
    m_last_change_time = getUpTimeSeconds();
}

void QueueItem::setLastAttemptTime(uint64_t value)
{
    if (value)
    {
        m_last_attempt = value;
    }
    else
    {
        m_last_attempt = getUpTimeSeconds();
        m_num_attempts++;
    }
}

uint64_t QueueItem::getExpirationDate() const
{
    uint64_t base = m_added;

    if (m_released && m_released > base)
    {
        base = m_released;
    }

    return base + RoutingQueue::getTimeToExpire() * 1000;
}

static bool compare(const std::unique_ptr<QueueItem>& a, const std::unique_ptr<QueueItem>& b)
{
    double priority
        = ((b->getPriority() + 1.0) * (1.1 - b->getPenalty())) - ((a->getPriority() + 1.0) * (1.1 - a->getPenalty()));

    if (floor(priority) != 0.0)
        return priority >= 0;

    // okay, same priorities, compare expiration timestamps

    return a->getExpirationDate() < b->getExpirationDate();
}

QueueItem::~QueueItem()
{
}

QueueWorker::QueueWorker(uint64_t worker_id, std::unique_ptr<QueueItem> ptr, int channel)
: somi::parallel::worker(worker_id)
, SomiLogger(getLogStorageFactory(), SOMI_QUEUE_LOG)
, m_timeout(60)
, m_channel(channel)
, m_status(QWS_UNKNOWN)
, m_queue_item_ptr(std::move(ptr))
, m_sentBytes(0)
, m_originatedBytes(0)
, m_spentMilliseconds(0)
{
}

QueueWorker::~QueueWorker(void)
{
}

const char* QueueWorker::getWorkStatusStr() const
{
    switch (m_status)
    {
        case QWS_FINISHED:
            return "finished";
        case QWS_PARTIALLYFINISHED:
            return "patially finished";
        case QWS_NOROUTETOHOST:
            return "no route to host";
        case QWS_WRONGPARAMS:
            return "task wrong params";
        case QWS_CANTCREATEASSOC:
            return "can't create association";
        case QWS_CANTREQUESTASSOC:
            return "can't request association";
        case QWS_TIMEOUT:
            return "timeout";
        case QWS_DATANOTFOUND:
            return "data not found";
        case QWS_TRANSFERFAILED:
            return "transfer failed";
        case QWS_CANCELLED:
            return "cancelled";
        case QWS_ONPAUSE:
            return "paused";
        case QWS_WAITING:
            return "waiting";
        default:
            return "unknown";
    }
    return "unknown";
}

void QueueWorker::updateLinkInfo(uint64_t sentBytes, uint64_t originatedBytes, uint64_t spentTime)
{
    m_sentBytes = m_sentBytes + sentBytes;
    m_spentMilliseconds = m_spentMilliseconds + spentTime;
    m_originatedBytes = m_originatedBytes + originatedBytes;

    if (m_spentMilliseconds && getQueueItemPtr())
    {
        getQueueItemPtr()->setTransferSpeed(static_cast<unsigned int>((1000 * m_sentBytes) / m_spentMilliseconds));
        getQueueItemPtr()->setBytesSent(m_sentBytes);
        getQueueItemPtr()->setBytesOriginated(m_originatedBytes);
    }
}

void QueueWorker::setLinkInfo(uint64_t sentBytes, uint64_t originatedBytes, uint64_t spentTime)
{
    m_sentBytes = sentBytes;
    m_spentMilliseconds = spentTime;
    m_originatedBytes = originatedBytes;

    if (m_spentMilliseconds && getQueueItemPtr())
    {
        getQueueItemPtr()->setTransferSpeed(static_cast<unsigned int>((1000 * m_sentBytes) / m_spentMilliseconds));
        getQueueItemPtr()->setBytesSent(m_sentBytes);
        getQueueItemPtr()->setBytesOriginated(m_originatedBytes);
    }
}

#define LOCK_STORAGE_STUDY(STUDY_WRLOCK)                                                                                     \
    storage = getStorageManager()->getStorageByUID(m_queue_item_ptr->getStorageUid());                                       \
    if (!storage)                                                                                                            \
    {                                                                                                                        \
        _somiVLOG_ERR("%" PRIu64 ": Can't get storage entry #%s", getWorkerID(), m_queue_item_ptr->getStorageUid().c_str()); \
        m_status = QWS_DATANOTFOUND;                                                                                         \
        goto failed;                                                                                                         \
    }                                                                                                                        \
    study = storage->getStudy(m_queue_item_ptr->getStudyUid(), STUDY_WRLOCK);                                                \
    if (!study)                                                                                                              \
    {                                                                                                                        \
        _somiVLOG_ERR("%" PRIu64 ": Can't get study object #%s", getWorkerID(), m_queue_item_ptr->getStudyUid().c_str());    \
        m_status = QWS_DATANOTFOUND;                                                                                         \
        goto failed;                                                                                                         \
    }                                                                                                                        \
    studyLocker.setLock(study, false, STUDY_WRLOCK, true);


void QueueWorker::run()
{
    OFCondition cond;
    std::string callingAE, calledAE;
    std::string callingAddr;
    std::string host;
    std::string entryName;
    int sendPort;
    SomiStorageItemLocker studyLocker;
    std::list<deImageRouteParams> imageList;
    bool hasImages = false;
    bool sendMPPS = false;
    bool pathInitialUpdateIsRequired = false;
    std::unordered_map<std::string, std::unordered_map<std::string, int>> imageParams;

    std::shared_ptr<SomiStorage> storage;
    SomiStorageStudy* study = NULL;

    bool routeEntryDefined = false;
    unsigned long routeIndex = 0;
    std::string routeCallingAEConversion;
    bool routeCompletedOnly;
    std::vector<somi::net::Address> routeDstAddress;
    bool routeEnabled;
    unsigned int routeWaitFirstImage;

    bool remoteEntryDefined = false;
    unsigned long aeRemoteIndex = 0;
    std::string aeRemoteUID;
    somi::net::Address aeRemoteAddress;
    std::unordered_map<std::string, std::set<std::string>> aeRemoteDimseStatusOptions;
    bool aeRemoteEnabled;
    std::string aeRemoteLocalAddr;
    std::string aeRemoteLocalAE;
    int aeRemoteMaxConcurrentConnections;
    somi::props::AeRemoteEntry::SendMpps aeRemoteSendMPPS;
    somi::props::AeRemoteEntry::StorageCommitMode aeRemoteStorageCommitMode;

    bool localEntryDefined = false;
    unsigned long aeLocalIndex = 0;

    somi::net::StatisticStopWatch globalUpdater;
    somi::net::StatisticStopWatch routerUpdater;
    somi::net::StatisticStopWatch remoteEntryUpdater;
    somi::net::StatisticStopWatch routeEntryUpdater;
    somi::net::StatisticStopWatch localEntryUpdater;
    uint64_t startTime = 0;
    bool skipUnknownSOPClasses = true;
    bool studyComplete = false;
    unsigned long sentImages = 0, badImages = 0;
    uint64_t bytesReceived = 0, bytesSent = 0, prev_bytesReceived = 0, prev_bytesSent = 0, originatedBytes = 0;
    unsigned long studyImages, studySentImages;
    uint64_t lastSendStatusFlushTime = 0;
    somi::net::DicomSession session;
    std::unique_ptr<somi::dicom::scu> scu;
    somi::net::Address study_addr;
    somi::net::Address filter_local;
    somi::net::Address filter_src;
    int studyPort = 0;
    bool has_filter_params = false;

    // object transfer statistics
    struct _QueueRunObjectStatus
    {
        bool sent_okay;
        uint64_t start_time_ms;
        uint64_t end_time_ms;
        uint64_t size;
        std::string status;

        _QueueRunObjectStatus() : sent_okay(false), start_time_ms(0), end_time_ms(0), size(0), status("")
        {
        }
        _QueueRunObjectStatus(
            bool v_sent_okay, uint64_t v_start_time_ms, uint64_t v_end_time_ms, uint64_t v_size, std::string v_status)
        : sent_okay(v_sent_okay)
        , start_time_ms(v_start_time_ms)
        , end_time_ms(v_end_time_ms)
        , size(v_size)
        , status(v_status)
        {
        }
    };

    // buffer for transfers statistic, we flush it to database at the some time
    std::unordered_map<std::string, _QueueRunObjectStatus> objectSendStatus;
    typedef std::unordered_map<std::string, _QueueRunObjectStatus>::iterator objectSendStatusIterator;

    _somiVLOG_WARN("%" PRIu64 ": Trying to route study %s, storage %s, route path %s channel %d",
        getWorkerID(),
        m_queue_item_ptr->getStudyUid().c_str(),
        m_queue_item_ptr->getStorageUid().c_str(),
        m_queue_item_ptr->getDestinationUid().c_str(),
        m_channel);

    LOCK_STORAGE_STUDY(false);

    if (!study->getListOfImageSOPClassesAndTransferSyntaxes(imageParams))
    {
        _somiVLOG_ERR("%" PRIu64 ": Can't get list of SOP/Tr.Syntaxes, storage %s, study %s",
            getWorkerID(),
            storage->getName().c_str(),
            m_queue_item_ptr->getStudyUid().c_str());
        m_status = QWS_DATANOTFOUND;
        goto failed;
    }

    pathInitialUpdateIsRequired
        = study->updateSendPath(session, m_queue_item_ptr->getDestinationUid(), m_queue_item_ptr->getLogUid());
    studyComplete = study->isComplete();
    studyImages = study->getNumImages();
    getQueueItemPtr()->setNumImages(study->getNumImages());

    if (m_queue_item_ptr->getIsRouting())
    {
        study->getRoutePathImages(true, m_queue_item_ptr->getDestinationUid(), imageList, hasImages);
    }
    else
    {
        study->getSendPathImages(
            true, m_queue_item_ptr->getDestinationUid(), m_queue_item_ptr->getLogUid(), imageList, hasImages);
    }

    if (!study->getLocalAE(study_addr))
    {
        _somiVLOG_WARN("%" PRIu64 ": Can't get storage %s, study %s original AE which received it",
            getWorkerID(),
            storage->getName().c_str(),
            m_queue_item_ptr->getStudyUid().c_str());
    }
    studyPort = study_addr.port().tcp_port();
    studySentImages = studyImages - imageList.size();
    getQueueItemPtr()->setNumSentImages(studySentImages);

    has_filter_params = (study->getLocalAE(filter_local) && study->getSourceAE(filter_src, 0));

    // study should be unlocked as soon as it possible
    studyLocker.unlock(false);

    skipUnknownSOPClasses = !getAES()->get_aeDefaultAcceptUnknownSOPClasses();

    if (m_queue_item_ptr->getIsRouting())
    {
        if (!getRouteManager()->getEntry(m_queue_item_ptr->getDestinationUid(),
                [&](const auto& entry_index, const auto& entry)
                {
                    routeCallingAEConversion = entry.callingAeconversion;
                    routeCompletedOnly = entry.completedOnly;
                    routeDstAddress = entry.dstAddress;
                    routeEnabled = entry.enabled;
                    routeEntryDefined = true;
                    routeIndex = entry_index;
                    routeWaitFirstImage = entry.waitFirstImage * 1000;
                }))
        {
            _somiVLOG_WARN(
                "%" PRIu64 ": Can't get route entry #%s", getWorkerID(), m_queue_item_ptr->getDestinationUid().c_str());
            _somiVLOG_WARN("%" PRIu64 ": No route %s to host, remove it from study paths",
                getWorkerID(),
                m_queue_item_ptr->getDestinationUid().c_str());
            m_status = QWS_NOROUTETOHOST;

            LOCK_STORAGE_STUDY(true);

            storage->closeStudyRoutePath(*study, m_queue_item_ptr->getDestinationUid(), "wrong path");
            storage->updateStudyDbRecord(*study);
            storage->updateStudyDbRouteInfo(*study, m_queue_item_ptr->getDestinationUid(), "wrong path");

            goto failed;
        }

        if (getRouteManager()->getLogFilter() > getLogFilter())
            setLogFilter(getRouteManager()->getLogFilter());

        if (!routeEnabled)
        {
            _somiVLOG_INFO("%" PRIu64 ": Route path %s is disabled, remove study %s from queue",
                getWorkerID(),
                somi::net::to_string(routeDstAddress).c_str(),
                m_queue_item_ptr->getStudyUid().c_str());

            m_status = QWS_NOROUTETOHOST;

            LOCK_STORAGE_STUDY(true);

            storage->closeStudyRoutePath(*study, m_queue_item_ptr->getDestinationUid(), "disabled path");
            storage->updateStudyDbRecord(*study);
            storage->updateStudyDbRouteInfo(*study, m_queue_item_ptr->getDestinationUid(), "disabled path");

            goto failed;
        }

        callingAE = routeCallingAEConversion;

        // remoteEntry = routeEntry->getNextAvailableRemoteDevice(m_channel, m_queue_item_ptr->getStorageUid(),
        // m_queue_item_ptr->getStudyUid());

        if (routeDstAddress.size() == 0
            || !getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
                routeDstAddress.front(),
                [&](const auto& index, const auto& entry)
                {
                    entryName = SomiAeRemoteManager::entryName(index, entry);
                    aeRemoteAddress = entry.address;
                    aeRemoteDimseStatusOptions = entry.dimseStatusOptions;
                    aeRemoteEnabled = entry.enabled;
                    aeRemoteUID = entry.uid;
                    remoteEntryDefined = true;
                    aeRemoteIndex = index;
                    aeRemoteLocalAddr = entry.localAddr;
                    aeRemoteLocalAE = entry.localAe;
                    aeRemoteMaxConcurrentConnections = entry.maxConcurrentConnections;
                    aeRemoteSendMPPS = entry.sendMpps;
                    aeRemoteStorageCommitMode = entry.storageCommitMode;

                    if (aeRemoteLocalAE.length())
                        callingAE = aeRemoteLocalAE;

                    enum_somiLogLevel remoteEntryLogLevel = SomiAeRemoteManager::logLevel(entry.logLevel);

                    if (remoteEntryLogLevel > getLogFilter())
                        setLogFilter(remoteEntryLogLevel);
                }))
        {
            _somiVLOG_WARN("%" PRIu64 ": Can't get route destination AE entry %s",
                getWorkerID(),
                somi::net::to_string(routeDstAddress).c_str());
            _somiVLOG_WARN("%" PRIu64 ": No route %s to host, remove it from study paths",
                getWorkerID(),
                m_queue_item_ptr->getDestinationUid().c_str());
            m_status = QWS_NOROUTETOHOST;

            LOCK_STORAGE_STUDY(true);

            storage->closeStudyRoutePath(*study, m_queue_item_ptr->getDestinationUid(), "wrong path");
            storage->updateStudyDbRecord(*study);
            storage->updateStudyDbRouteInfo(*study, m_queue_item_ptr->getDestinationUid(), "wrong path");

            goto failed;
        }
    }
    else
    {
        if (!getAES()->getRemoteAEManager()->getEntry(m_queue_item_ptr->getDestinationUid(),
                [&](const auto& index, const auto& entry)
                {
                    entryName = SomiAeRemoteManager::entryName(index, entry);
                    aeRemoteAddress = entry.address;
                    aeRemoteDimseStatusOptions = entry.dimseStatusOptions;
                    aeRemoteEnabled = entry.enabled;
                    aeRemoteUID = entry.uid;
                    remoteEntryDefined = true;
                    aeRemoteIndex = index;
                    aeRemoteLocalAddr = entry.localAddr;
                    aeRemoteLocalAE = entry.localAe;
                    aeRemoteMaxConcurrentConnections = entry.maxConcurrentConnections;
                    aeRemoteSendMPPS = entry.sendMpps;
                    aeRemoteStorageCommitMode = entry.storageCommitMode;

                    if (aeRemoteLocalAE.length())
                        callingAE = aeRemoteLocalAE;

                    enum_somiLogLevel remoteEntryLogLevel = SomiAeRemoteManager::logLevel(entry.logLevel);

                    if (remoteEntryLogLevel > getLogFilter())
                        setLogFilter(remoteEntryLogLevel);
                }))
        {
            _somiVLOG_WARN("%" PRIu64 ": No route %s to host, remove it from study paths",
                getWorkerID(),
                m_queue_item_ptr->getDestinationUid().c_str());
            m_status = QWS_NOROUTETOHOST;

            LOCK_STORAGE_STUDY(true);

            study->closeSendPath(m_queue_item_ptr->getDestinationUid(), m_queue_item_ptr->getLogUid(), "wrong path");

            goto failed;
        }

        if (!aeRemoteEnabled)
        {
            _somiVLOG_INFO("%" PRIu64 ": Destination device %s is disabled, remove study %s from queue",
                getWorkerID(),
                aeRemoteAddress.toString().c_str(),
                m_queue_item_ptr->getStudyUid().c_str());
            m_status = QWS_NOROUTETOHOST;

            LOCK_STORAGE_STUDY(true);

            study->closeSendPath(m_queue_item_ptr->getDestinationUid(), m_queue_item_ptr->getLogUid(), "disabled path");

            goto failed;
        }
    }

    if (m_queue_item_ptr->getIsRouting())
    {
        if (!studyComplete)
        {
            if (routeCompletedOnly)
            {
                m_status = QWS_WAITING;
                goto failed;
            }

            if (imageList.size() && !hasImages && routeWaitFirstImage)
            {
                uint64_t now = getTimeMilliseconds();
                uint64_t r = m_queue_item_ptr->getTimeAdded() + routeWaitFirstImage;

                if (r > now)
                {
                    _somiVLOG_WARN("Waiting for radiology images, %d seconds left", static_cast<int>((r - now) / 1000));
                    m_status = QWS_WAITING;
                    goto failed;
                }
            }
        }
    }

    calledAE = aeRemoteAddress.path().toString();
    if (callingAE.length())
    {
        if (callingAE == "*")
        {
            // asterisk command to use original study source ae as a calling device name
            if (filter_src.path().defined())
            {
                // use study source AE as a calling application name (AE transparent mode)
                callingAE = filter_src.path().toString();
                // do not look for local ip binding interface
                // mb better to bind ? discuss it later
                studyPort = 0;
            }
            else
            {
                // fallback to study local application (original local AE received this study)
                callingAE = study_addr.path().toString();
            }
        }
        else if (callingAE == "**")
        {
            // double asterisk command to use last known study source ae as a calling device name

            somi::net::Address n_filter_src;

            if (study->getSourceAE(n_filter_src, static_cast<off_t>(-1)) && n_filter_src.defined())
            {
                // use "last known" study source AE as a calling application name (AE transparent mode)
                filter_src = n_filter_src;
                callingAE = filter_src.path().toString();
                studyPort = 0;
            }
            else if (filter_src.path().defined())
            {
                // use study source AE as a calling application name (AE transparent mode)
                callingAE = filter_src.path().toString();
                // do not look for local ip binding interface
                // mb better to bind ? discuss it later
                studyPort = 0;
            }
            else
            {
                // fallback to study local application (original local AE received this study)
                callingAE = study_addr.path().toString();
            }
        }
        else
        {
            // okay, use ae title provided by route or remote entry settings (see above)
            // do not look for local ip binding interface
            studyPort = 0;
        }
    }
    else
    {
        callingAE = study_addr.path().toString();
    }

    host = aeRemoteAddress.host().tcp_hostname();
    sendPort = aeRemoteAddress.port().tcp_port();

    sendMPPS = aeRemoteSendMPPS != somi::props::AeRemoteEntry::SendMpps::kDisabled;

    startTime = getTimeMilliseconds();

    globalUpdater.start(getAES());
    routerUpdater.start(getRouteManager());

    remoteEntryUpdater.start(aeRemoteIndex, getAES()->getRemoteAEManager());

    if (routeEntryDefined)
        routeEntryUpdater.start(routeIndex, getRouteManager());

    if (study_addr.path().defined() && studyPort >= 0)
    {
        getAES()->getLocalAEManager()->findEntry(
            somi::net::Address(
                somi::net::Scheme::Type::any, somi::net::Host("*"), somi::net::Port(studyPort), study_addr.path()),
            [&](const auto& index, const auto& entry)
            {
                localEntryDefined = true;
                aeLocalIndex = index;

                if (aeRemoteLocalAddr == "+")
                {
                    //               callingAddr = studyAddr;
                    callingAddr = entry.address.host().tcp_hostname();
                }

                if (skipUnknownSOPClasses && entry.acceptUnknownSopclasses)
                {
                    skipUnknownSOPClasses = false;
                }

                localEntryUpdater.start(aeLocalIndex, getAES()->getLocalAEManager());
            });
    }

    cond = getAES()->getRemoteAEManager()->openSCU(
        somi::net::Address(
            somi::net::Scheme::Type::any, somi::net::Host(callingAddr), somi::net::Port(), somi::net::Path(callingAE)),
        aeRemoteIndex,
        scu,
        0);

    if (!imageList.size() && !studyComplete)
    {
        // no images to send...
        m_status = QWS_FINISHED;
        goto failed;
    }

    if (scu)
    {
        // copy connection id from scu object, we need this for chained logging
        setLogChainId(scu->getLogChainId());
    }

    session = somi::net::DicomSession(getLogChainId(),
        somi::net::Address(
            somi::net::Scheme::Type::any, somi::net::Host(callingAddr), somi::net::Port(), somi::net::Path(callingAE)),
        somi::net::Address(
            somi::net::Scheme::Type::any, somi::net::Host(host), somi::net::Port(sendPort), somi::net::Path(calledAE)));

    // check if we need to set initial my_ae and my_host for this path
    if (pathInitialUpdateIsRequired)
    {
        LOCK_STORAGE_STUDY(true);
        study->updateSendPath(session, m_queue_item_ptr->getDestinationUid(), m_queue_item_ptr->getLogUid());
        studyLocker.unlock(false);
    }

    session.startTime(getTimeMilliseconds());

    if (cond.bad() || !scu)
    {
        _somiVLOG_ERR(
            "%" PRIu64 ": Can't create DICOM SCU object for remote AE %s, %s", getWorkerID(), entryName.c_str(), cond.text());
        m_status = QWS_WRONGPARAMS;
        goto failed;
    }
    scu->showPresentationContexts(true);

    _somiVLOG_INFO("%" PRIu64 ": Set study %s destination to %s, %" SIZE_T_FMT " unsent images",
        getWorkerID(),
        m_queue_item_ptr->getStudyUid().c_str(),
        entryName.c_str(),
        imageList.size());

    cond = scu->createAssociation();
    if (cond.bad())
    {
        _somiVLOG_ERR("%" PRIu64 ": Can't create DICOM Association with remote AE %s from local AE %s, %s",
            getWorkerID(),
            entryName.c_str(),
            callingAE.c_str(),
            cond.text());
        m_status = QWS_CANTCREATEASSOC;
        updateLinkInfo(0, 0, getTimeMilliseconds() - startTime);
        goto failed;
    }

    if (sendMPPS)
    {
        if (scu->addMPPSContext().bad()) {}
    }

    if (aeRemoteStorageCommitMode != somi::props::AeRemoteEntry::StorageCommitMode::kDisabled)
    {
        if (scu->addCommitContext().bad()) {}
    }

    cond = scu->createPresentationContexts(session, imageParams, ASC_SC_ROLE_DEFAULT, skipUnknownSOPClasses);

    {
        auto vfirst = imageList.begin();
        auto vend = imageList.end();

        // check disabled SOP classes and mark appropriate images as skipped
        std::string lastRemovedSOP, lastOkSOP;
        while (vfirst != vend)
        {
            bool skip_image = false;
            if (lastOkSOP == (*vfirst).SOPClassUID) {}
            else if (lastRemovedSOP == (*vfirst).SOPClassUID)
            {
                skip_image = true;
            }
            else if (!scu->hasRequestedPresentationContext((*vfirst).SOPClassUID))
            {
                lastRemovedSOP = (*vfirst).SOPClassUID;
                skip_image = true;
            }
            else
            {
                lastOkSOP = (*vfirst).SOPClassUID;
            }

            if (skip_image)
            {
                // remove image from outgoing queue
                _somiVLOG_WARN("%" PRIu64 ": Skip image %s (SOP Class %s is disabled), remove it from routing",
                    getWorkerID(),
                    (*vfirst).InstanceUID.c_str(),
                    (*vfirst).SOPClassUID.c_str());
                uint64_t skipTime = getTimeMilliseconds();
                LOCK_STORAGE_STUDY(true);

                study->markImageSent(session,
                    m_queue_item_ptr->getDestinationUid(),
                    (*vfirst).InstanceUID,
                    false,
                    skipTime,
                    skipTime,
                    0,
                    m_queue_item_ptr->getLogUid(),
                    "skip");

                studyLocker.unlock(false);

                vfirst = imageList.erase(vfirst);
                continue;
            }
            vfirst++;
        }

        if (!imageList.size())
        {
            // no images in the queue, go to sleep
            m_status = QWS_FINISHED;
            if (aeRemoteStorageCommitMode == somi::props::AeRemoteEntry::StorageCommitMode::kDisabled)
                goto failed;
        }
    }

    // setup transformations IN parameters
    if (has_filter_params)
        scu->setAutomationParams(filter_src, filter_local);

    // request association
    cond = scu->requestAssociation();
    if (cond.bad())
    {
        if (cond == DIMSE_NOVALIDPRESENTATIONCONTEXTID)
        {
            _somiVLOG_ERR("%" PRIu64 ": No acceptable objects in study %s for remote device %s, will wait for next image...",
                getWorkerID(),
                m_queue_item_ptr->getStudyUid().c_str(),
                entryName.c_str());
            m_status = QWS_FINISHED;
        }
        else
        {
            _somiVLOG_ERR("%" PRIu64 ": Can't request association to remote AE %s study %s (%s)",
                getWorkerID(),
                entryName.c_str(),
                m_queue_item_ptr->getStudyUid().c_str(),
                cond.text());
            m_status = QWS_CANTREQUESTASSOC;
        }
        goto failed;
    }

    scu->getPeerStatistics(&prev_bytesReceived, &prev_bytesSent);

    if (sendMPPS)
    {
        std::string ppsStatus;
        std::string mppsUid, ppsId;

        LOCK_STORAGE_STUDY(false);

        bool getStatusResult = study->getMPPSStatus(aeRemoteUID, mppsUid, ppsStatus);

        if (!getStatusResult)
        {
            std::unique_ptr<SomiStorageImage> iup = study->allocImage(false, "", false);

            studyLocker.unlock(false);

            DcmFileFormat* object;
            if (iup && (object = iup->getDicom()))
            {
                DcmDataset* dset = object->getDataset();

                if (dset)
                {
                    ppsStatus = "IN PROGRESS";
                    if (scu->createMPPS(mppsUid, ppsId, callingAE, ppsStatus, *dset).good())
                    {
                        LOCK_STORAGE_STUDY(true);
                        study->setMPPSStatus(aeRemoteUID, mppsUid, "IN PROGRESS");
                        studyLocker.unlock(false);
                    }
                }
            }
        }
        else
        {
            studyLocker.unlock(false);
        }
    }

    sentImages = 0;

    cond = scu->transferInit();
    if (cond.bad())
    {
        _somiVLOG_ERR("%" PRIu64 ": Can't initialize transfer from %s to %s [%s]",
            getWorkerID(),
            scu->getCallingAddress().toString().c_str(),
            scu->getCalledAddress().toString().c_str(),
            cond.text());
        m_status = QWS_CANTREQUESTASSOC;  // the most suitable status
        goto failed;
    }

    lastSendStatusFlushTime = getUpTimeSeconds();

    {
        auto vfirst = imageList.begin();
        auto vend = imageList.end();
        while (!m_queue_item_ptr->isCancelled() && !m_queue_item_ptr->isOnPause() && !cancelled() && vfirst != vend)
        {
            std::string pathToDicom;
            uint64_t origFileSize = 0;

            _somiVLOG_DEBUG("%" PRIu64 ": Requesting image %s from storage", getWorkerID(), (*vfirst).InstanceUID.c_str());

            //_somiVLOG_ERR("%u: Requesting image %s from storage, time %lu", getWorkerID(), name, getTimeMilliseconds());

            LOCK_STORAGE_STUDY(false);

            std::unique_ptr<SomiStorageImage> iup = study->allocImage(true, (*vfirst).InstanceUID, false);

            studyLocker.unlock(false);

            if ((iup != nullptr) && (iup->getDSI() != nullptr))
            {
                pathToDicom = iup->getPathDicom();
                if (pathToDicom.length())
                {
                    _somiVLOG_INFO(
                        "%" PRIu64 ": Sending file (image) %s to %s", getWorkerID(), pathToDicom.c_str(), entryName.c_str());
                    uint64_t b_peer_bytes_received, b_peer_bytes_sent;
                    uint64_t a_peer_bytes_received, a_peer_bytes_sent;
                    uint64_t peer_start_time, peer_end_time;

                    scu->getPeerStatistics(&b_peer_bytes_received, &b_peer_bytes_sent);
                    peer_start_time = getTimeMilliseconds();

                    cond = scu->storeFile(pathToDicom.c_str(), &origFileSize);

                    scu->getPeerStatistics(&a_peer_bytes_received, &a_peer_bytes_sent);
                    peer_end_time = getTimeMilliseconds();

                    if (cond.good())
                    {
                        _somiVLOG_DEBUG("%" PRIu64 ": Image %s (%s) was sent",
                            getWorkerID(),
                            (*vfirst).InstanceUID.c_str(),
                            pathToDicom.c_str());

                        objectSendStatus[(*vfirst).InstanceUID] = _QueueRunObjectStatus(
                            true, peer_start_time, peer_end_time, a_peer_bytes_sent - b_peer_bytes_sent, "");

                        sentImages++;
                        getQueueItemPtr()->setNumSentImages(++studySentImages);
                    }
                    else
                    {
                        _somiVLOG_DEBUG("%" PRIu64 ": Unable to send image %s (%s) -> %s, %s",
                            getWorkerID(),
                            (*vfirst).InstanceUID.c_str(),
                            pathToDicom.c_str(),
                            entryName.c_str(),
                            cond.text());


                        std::string _send_status;
                        bool _studyTransferTryFailed = false;

                        if (cond == EC_CannotChangeRepresentation)
                        {
                            // seems like bad dicom, mark it, report and continue
                            _somiVLOG_WARN("%" PRIu64
                                           ": Cannot change pixel representation for image %s (%s), %s, remove it from routing",
                                getWorkerID(),
                                m_queue_item_ptr->getStorageName().c_str(),
                                (*vfirst).InstanceUID.c_str(),
                                pathToDicom.c_str());

                            _send_status = "conv-failed";
                            badImages++;
                        }
                        else if (cond == DIMSE_BADDATA || cond.module() == OFM_dcmdata)
                        {
                            // seems like bad dicom, mark it, report and continue
                            _somiVLOG_WARN("%" PRIu64 ": Bad dicom image %s (%s), %s, remove it from routing",
                                getWorkerID(),
                                (*vfirst).InstanceUID.c_str(),
                                pathToDicom.c_str(),
                                cond.text());

                            _send_status = "bad-data";
                            badImages++;
                        }
                        else if (cond.module() == OFM_dcmnet && cond.code() == DIMSEC_UNEXPECTEDRESPONSE)
                        {
                            // something unexpected happened during c-store (Dimse status code != 0x0000), switch to next object
                            // ?
                            DIC_US statusCode = scu->getLastStatusCode();

                            std::string statusCodeStr = short2hex(statusCode);

                            bool _skip_image = false;

                            auto opt_it = aeRemoteDimseStatusOptions.find(statusCodeStr);
                            if (opt_it != aeRemoteDimseStatusOptions.end())
                            {
                                if (opt_it->second.find("skip") != opt_it->second.end())
                                    _skip_image = true;
                            }

                            if (_skip_image)
                            {
                                _somiVLOG_WARN(
                                    "%" PRIu64
                                    ": C-Store SCP returned status (%04x) for dicom object %s (%s), %s, remove it from routing",
                                    getWorkerID(),
                                    statusCode,
                                    (*vfirst).InstanceUID.c_str(),
                                    pathToDicom.c_str(),
                                    cond.text());

                                _send_status = "skip-status-" + short2hex(statusCode);
                                badImages++;
                            }
                            else
                            {
                                _somiVLOG_WARN(
                                    "%" PRIu64
                                    ": C-Store SCP returned status (%04x) for dicom object %s (%s), %s, wait for good status",
                                    getWorkerID(),
                                    statusCode,
                                    (*vfirst).InstanceUID.c_str(),
                                    pathToDicom.c_str(),
                                    cond.text());
                                _studyTransferTryFailed = true;
                            }
                        }
                        else if (cond == DIMSE_NOVALIDPRESENTATIONCONTEXTID)
                        {
                            // seems like bad dicom, mark it, report and continue
                            _somiVLOG_WARN("%" PRIu64
                                           ": Remote device %s rejected all syntaxes for image %s, remove it from routing",
                                getWorkerID(),
                                entryName.c_str(),
                                (*vfirst).InstanceUID.c_str());

                            _send_status = "reject";
                            badImages++;
                        }
                        else
                        {
                            // something else, lets return study to queue
                            _studyTransferTryFailed = true;
                        }

                        if (_studyTransferTryFailed)
                        {
                            // return study back to the queue and try to send it next time
                            m_status = QWS_TRANSFERFAILED;

                            getRouteManager()->updateNumErrors(routeIndex, 1);

                            // flush all current statuses
                            LOCK_STORAGE_STUDY(true);
                            for (objectSendStatusIterator itstatus = objectSendStatus.begin();
                                 itstatus != objectSendStatus.end();
                                 ++itstatus)
                            {
                                study->markImageSent(session,
                                    m_queue_item_ptr->getDestinationUid(),
                                    itstatus->first,
                                    itstatus->second.sent_okay,
                                    itstatus->second.start_time_ms,
                                    itstatus->second.end_time_ms,
                                    itstatus->second.size,
                                    m_queue_item_ptr->getLogUid(),
                                    itstatus->second.status.length() ? itstatus->second.status.c_str() : NULL);
                            }
                            objectSendStatus.clear();

                            studyLocker.unlock(false);

                            goto failed;
                        }
                        else
                        {
                            // mark this dicom object as failed and continue to send study
                            objectSendStatus[(*vfirst).InstanceUID]
                                = _QueueRunObjectStatus(false, peer_start_time, peer_end_time, 0, _send_status);
                        }
                    }
                }
                else
                {
                    _somiVLOG_WARN("%" PRIu64 ": Can't get image %s dicom file from storage %s",
                        getWorkerID(),
                        (*vfirst).InstanceUID.c_str(),
                        m_queue_item_ptr->getStorageName().c_str());

                    objectSendStatus[(*vfirst).InstanceUID] = _QueueRunObjectStatus(false, 0, 0, 0, "open-failed");

                    badImages++;
                }
            }
            else
            {
                _somiVLOG_WARN("%" PRIu64 ": Can't get image '%s' from storage '%s', remove from routing",
                    getWorkerID(),
                    (*vfirst).InstanceUID.c_str(),
                    m_queue_item_ptr->getStorageName().c_str());

                objectSendStatus[(*vfirst).InstanceUID] = _QueueRunObjectStatus(false, 0, 0, 0, "storage-failed");

                badImages++;
            }

            originatedBytes += origFileSize;

            scu->getPeerStatistics(&bytesReceived, &bytesSent);

            setLinkInfo(bytesSent + bytesReceived, originatedBytes + bytesReceived, getTimeMilliseconds() - startTime);

            if (objectSendStatus.size() >= ROUTE_STATUS_SIZE_FLUSH_THRESHOLD
                || (getUpTimeSeconds() - lastSendStatusFlushTime) >= ROUTE_STATUS_TIME_FLUSH_THRESHOLD)
            {
                LOCK_STORAGE_STUDY(true);

                for (objectSendStatusIterator itstatus = objectSendStatus.begin(); itstatus != objectSendStatus.end();
                     ++itstatus)
                {
                    study->markImageSent(session,
                        m_queue_item_ptr->getDestinationUid(),
                        itstatus->first,
                        itstatus->second.sent_okay,
                        itstatus->second.start_time_ms,
                        itstatus->second.end_time_ms,
                        itstatus->second.size,
                        m_queue_item_ptr->getLogUid(),
                        itstatus->second.status.length() ? itstatus->second.status.c_str() : NULL);
                }
                objectSendStatus.clear();

                studyLocker.unlock(true);

                lastSendStatusFlushTime = getUpTimeSeconds();
            }
            vfirst++;
        }
    }

    cond = scu->transferEnd();
    if (cond.bad())
    {
        _somiVLOG_ERR("%" PRIu64 ": Can't finalize transfer from %s to %s [%s]",
            getWorkerID(),
            scu->getCallingAddress().toString().c_str(),
            scu->getCalledAddress().toString().c_str(),
            cond.text());
        // TODO: we have to refuse good statuses for all "transferred" objects
    }

    // all images are sent, wow!

    LOCK_STORAGE_STUDY(true);

    for (objectSendStatusIterator itstatus = objectSendStatus.begin(); itstatus != objectSendStatus.end(); ++itstatus)
    {
        study->markImageSent(session,
            m_queue_item_ptr->getDestinationUid(),
            itstatus->first,
            itstatus->second.sent_okay,
            itstatus->second.start_time_ms,
            itstatus->second.end_time_ms,
            itstatus->second.size,
            m_queue_item_ptr->getLogUid(),
            itstatus->second.status.length() ? itstatus->second.status.c_str() : NULL);
    }
    objectSendStatus.clear();
    // recheck completion (fully received) status
    studyComplete = study->isComplete();

    studyLocker.unlock(true);

    m_status = (sentImages + badImages) == imageList.size() ? QWS_FINISHED : QWS_PARTIALLYFINISHED;

    if (!m_queue_item_ptr->isCancelled() && !cancelled())
    {
        if ((aeRemoteStorageCommitMode == somi::props::AeRemoteEntry::StorageCommitMode::kCommitImmediately)
            || (aeRemoteStorageCommitMode == somi::props::AeRemoteEntry::StorageCommitMode::kCommitOnComplete
                && ((m_queue_item_ptr->getIsRouting() && studyComplete)
                    || (!m_queue_item_ptr->getIsRouting() && m_status == QWS_FINISHED))))
        {
            LOCK_STORAGE_STUDY(false);

            std::list<deImageRouteParams> lonci;

            study->getListOfNotCommitedImages(m_queue_item_ptr->getDestinationUid(), m_queue_item_ptr->getLogUid(), lonci);

            studyLocker.unlock(false);

            if (lonci.size())
            {
                std::string transactionUid;
                somi::list commit_objects, commit_suc, commit_fail;

                char tuid[128];

                transactionUid = dcmGenerateUniqueIdentifier(tuid);

                auto vfirst = lonci.begin();
                auto vend = lonci.end();

                while (vfirst != vend)
                {
                    commit_objects.Add((*vfirst).InstanceUID, (*vfirst).SOPClassUID, true);
                    vfirst++;
                }

                LOCK_STORAGE_STUDY(true);

                study->commitStart(transactionUid, m_queue_item_ptr->getDestinationUid(), m_queue_item_ptr->getLogUid());

                studyLocker.unlock(false);

                // todo: add configuration for the commit transaction life time
                somi::list transactionParams;

                transactionParams.Add("dest_uid", m_queue_item_ptr->getDestinationUid(), true);
                transactionParams.Add("log_uid", m_queue_item_ptr->getLogUid(), true);
                transactionParams.Add("study_uid", m_queue_item_ptr->getStudyUid(), true);
                transactionParams.Add("storage", m_queue_item_ptr->getStorageName(), true);
                transactionParams.Add64("time", getTimeMilliseconds(), true);

                somi::data::getKeyValues()->setValue(transactionUid, 2 * 60 * 60, transactionParams.ToString());

                OFCondition commit_cond = scu->commitSCU(false, transactionUid, commit_objects, commit_suc, commit_fail);
                if (commit_cond.good())
                {
                    LOCK_STORAGE_STUDY(true);

                    study->commitImages(transactionUid, commit_suc, commit_fail);

                    studyLocker.unlock(false);
                }
                else
                {
                    if (commit_cond == EC_WaitingForCommitmentData)
                    {
                        _somiVLOG_INFO("Put commit transaction %s to waiting queue", transactionUid.c_str());
                    }
                    else
                    {
                        _somiVLOG_WARN("Failed to send N-ACTION commitment request %s for study %s:%s (%s)",
                            transactionUid.c_str(),
                            m_queue_item_ptr->getStorageName().c_str(),
                            m_queue_item_ptr->getStudyUid().c_str(),
                            commit_cond.text());
                    }
                }

                if (commit_cond.good() || commit_cond != EC_WaitingForCommitmentData)
                {
                    LOCK_STORAGE_STUDY(true);

                    study->commitFinish(transactionUid, (commit_cond != EC_WaitingForCommitmentData) ? STATUS_Success : STATUS_Pending);

                    studyLocker.unlock(false);
                }
            }
        }

        if (sendMPPS && m_status == QWS_FINISHED)
        {
            std::string ppsStatusO;
            std::string mppsUid;

            LOCK_STORAGE_STUDY(false);

            bool getStatusResult = study->isComplete() && study->getMPPSStatus(aeRemoteUID, mppsUid, ppsStatusO);

            if (getStatusResult && ppsStatusO == "IN PROGRESS")
            {
                std::string ppsStatus = "COMPLETED";

                std::unique_ptr<SomiStorageImage> iup = study->allocImage(false, "", false);

                studyLocker.unlock(false);

                DcmFileFormat* object;
                if (iup && (object = iup->getDicom()))
                {
                    DcmDataset* dset = object->getDataset();

                    if (dset)
                    {
                        if (scu->updateMPPS(mppsUid, ppsStatus, *dset).good())
                        {
                            LOCK_STORAGE_STUDY(true);

                            study->setMPPSStatus(aeRemoteUID, mppsUid, ppsStatus);

                            studyLocker.unlock(false);
                        }
                    }
                }
            }
            else
            {
                studyLocker.unlock(false);
            }
        }

        LOCK_STORAGE_STUDY(true);
        // try to flush all cached changes in dsi
        studyLocker.unlock(true);
    }

    scu->getPeerStatistics(&bytesReceived, &bytesSent);

    _somiVLOG_INFO("%" PRIu64 ": %lu images are sent to %s (%lu bytes sent, %lu bytes originated, %lu bad images, status=%d",
        getWorkerID(),
        sentImages,
        entryName.c_str(),
        bytesSent,
        originatedBytes,
        badImages,
        m_status);

    globalUpdater.update(bytesReceived, bytesSent, originatedBytes);
    globalUpdater.stop();

    if (routeEntryDefined)
        getRouteManager()->updateNumErrors(routeIndex, badImages);

    if (sentImages && !cancelled())
    {
        // update local and remote hosts statistics
        remoteEntryUpdater.update(bytesReceived, bytesSent, originatedBytes);
        remoteEntryUpdater.stop();

        getAES()->getRemoteAEManager()->updateDICOMSent(
            aeRemoteIndex, getQueueItemPtr()->getStudyStatisticsUpdated() ? 0 : 1, sentImages);

        if (localEntryDefined)
        {
            localEntryUpdater.update(bytesReceived, bytesSent, originatedBytes);
            localEntryUpdater.stop();

            getAES()->getLocalAEManager()->updateDICOMSent(
                aeLocalIndex, getQueueItemPtr()->getStudyStatisticsUpdated() ? 0 : 1, sentImages);
        }

        if (routeEntryDefined)
        {
            routerUpdater.update(bytesReceived, bytesSent, originatedBytes);
            routerUpdater.stop();

            routeEntryUpdater.update(bytesReceived, bytesSent, originatedBytes);
            routeEntryUpdater.stop();

            getRouteManager()->updateDICOMRouted(
                routeIndex, getQueueItemPtr()->getStudyStatisticsUpdated() ? 0 : 1, sentImages);
        }

        getAES()->updateDICOMSent(getQueueItemPtr()->getStudyStatisticsUpdated() ? 0 : 1, sentImages);

        getQueueItemPtr()->setStudyStatisticsUpdated(true);
    }

failed:
    if (m_queue_item_ptr->isCancelled())
    {
        m_status = QWS_CANCELLED;
    }
    else if (m_queue_item_ptr->isOnPause())
    {
        m_status = QWS_ONPAUSE;
    }
}

// Queue Manager
RoutingQueue::RoutingQueue(unsigned int max_workers)
: somi::parallel::activemanager(max_workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_QUEUEMANAGER_LOG)
{
    m_lastCheckSentStudies = 0;
    m_lastCheckExpiredStudies = 0;
    m_lastCheckPenalties = 0;
    m_has_cancelled_items = false;
    m_lastDump = 0;
    m_nextCheckMaxSenders = 0;
    m_nextUpdateStatusTable = 0;
}

RoutingQueue::~RoutingQueue(void)
{
}

bool RoutingQueue::queueRoute(uint64_t added,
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
    uint64_t delayTime)
{
    QueueItem* study = new QueueItem(0,
        priority,
        storageName,
        storageUid,
        studyUid,
        seriesUid,
        objectUid,
        studyDetails,
        num_images,
        isComplete,
        routeUid,
        delayTime,
        "",
        "");

    chainLog(study);

    study->setTimeAdded(added);
    study->setTimeReleased(released);
// TODO: важно - возможно это время следует брать из кэша от предыдущих попыток
    study->setLastAttemptTime(getUpTimeSeconds());

    std::unique_lock locker(m_incomingMutex);
    m_incomings.emplace_back(study);

    return true;
}

bool RoutingQueue::queueSend(uint64_t added,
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
    uint64_t delayTime)
{
    QueueItem* study = new QueueItem(0,
        priority,
        storageName,
        storageUid,
        studyUid,
        seriesUid,
        objectUid,
        studyDetails,
        num_images,
        isComplete,
        "",
        delayTime,
        remoteUid,
        logUid);

    chainLog(study);

    study->setTimeAdded(added);
    study->setTimeReleased(released);

    std::unique_lock locker(m_incomingMutex);
    m_incomings.emplace_back(study);

    return true;
}

void RoutingQueue::updateStudy([[maybe_unused]] const std::string& storageName,
    const std::string& storageUid,
    const std::string& studyUid,
    const std::string& seriesUid,
    const std::string& objectUid,
    bool complete)
{
    std::string hashUid;

    MAKE_STUDY_QUEUE_HASH(hashUid, storageUid, studyUid, seriesUid, objectUid);

    auto locker = acquireManagerWriteLock();

    for (auto it1 = m_destinations.begin(); it1 != m_destinations.end(); it1++)
    {
        QueueDestination* dest = it1->second.get();

        auto it2 = dest->items.find(hashUid);
        if (it2 != dest->items.end())
        {
            QueueItem* task = (*it2).second;
            if (task)
                task->setComplete(complete);
        }
    }

    for (auto is1 = m_sent_studies.begin(); is1 != m_sent_studies.end(); is1++)
    {
        auto is2 = is1->second.find(hashUid);

        if (is2 != is1->second.end())
        {
            QueueItem* task = is2->second.get();
            if (task)
                task->setComplete(complete);
        }
    }
}

void RoutingQueue::makeTaskIndex(QueueItem& task) const
{
    static unsigned long taskRecordIndex = 0;

    do
    {
        taskRecordIndex++;

        if (taskRecordIndex == std::numeric_limits<decltype(taskRecordIndex)>::max())
        {
            taskRecordIndex = 1;
        }
    } while (m_indexed_tasks.find(taskRecordIndex) != m_indexed_tasks.end());

    task.setIndex(taskRecordIndex);
}

bool RoutingQueue::removeStudy(const QueueItem& study)
{
    // 1. remove reference to task from destinations
    auto it = m_destinations.find(study.getDestinationUid());
    if (it != m_destinations.end())
    {
        QueueDestination* dest = it->second.get();
        auto it1 = dest->items.find(study.getHashUid());
        if (it1 != dest->items.end())
        {
            // remove study from the hash
            dest->items.erase(it1);
        }
    }
    // remove reference to task from indexes
    m_indexed_tasks.erase(study.getIndex());

    return true;
}

bool RoutingQueue::addStudy(std::unique_ptr<QueueItem> study)
{
    //	std::unique_lock locker(m_incomingMutex);

    // try to find incoming study in list of "sent" and waiting for release studies
    auto it = m_sent_studies.find(study->getDestinationUid());
    if (it != m_sent_studies.end())
    {
        auto its = it->second.find(study->getHashUid());
        if (its != it->second.end())
        {
            // update schedule

            its->second->update(*study);

            std::swap(its->second, study);

            // remove "incoming" study from "sent"
            (*it).second.erase(its);
        }
    }

    // check incoming study in list of active (sending queue) studies

    // get pointer to "destination" node
    auto it1 = m_destinations.find(study->getDestinationUid());
    if (it1 != m_destinations.end())
    {
        QueueDestination* dest = it1->second.get();
        auto it2 = dest->items.find(study->getHashUid());
        if (it2 == dest->items.end())
        {
            // new study
            makeTaskIndex(*study);
            m_indexed_tasks[study->getIndex()] = study.get();
            dest->getPenalty(*study);
            dest->items[study->getHashUid()] = study.get();

            auto wanted_insert_pos = std::lower_bound(m_tasks.begin(), m_tasks.end(), study, compare);
            auto study_insert_pos = m_tasks.insert(wanted_insert_pos, std::move(study));

            uint64_t delayTime = (*study_insert_pos)->getDelayTime();
            uint64_t now = getTimeMilliseconds();

            if (delayTime)
            {
                if (delayTime > now)
                {
                    _somiVLOG_WARN("Study [%s:%s:%s] was added to queue but delayed until %s",
                        (*study_insert_pos)->getStorageName().c_str(),
                        (*study_insert_pos)->getStudyUid().c_str(),
                        (*study_insert_pos)->getStudyDetails().c_str(),
                        epoch2localtime_str(static_cast<time_t>(delayTime / 1000)).c_str());
                }
                else
                {
                    _somiVLOG_WARN("Skipping study [%s:%s:%s] delay params ( less than now ) %s (%lld) < %s, (%lld)",
                        (*study_insert_pos)->getStorageName().c_str(),
                        (*study_insert_pos)->getStudyUid().c_str(),
                        (*study_insert_pos)->getStudyDetails().c_str(),
                        epoch2localtime_str(static_cast<time_t>(delayTime / 1000)).c_str(),
                        static_cast<long long>(delayTime / 1000),
                        epoch2localtime_str(static_cast<time_t>(now / 1000)).c_str(),
                        static_cast<long long>(now / 1000));
                }
            }
        }
        else
        {
            // study already exists
            bool changed = it2->second->update(*study);

            if (changed && it2->second->getDelayTime())
            {
                _somiVLOG_INFO("Task [%s:%s:%s] was updated and re-scheduled until %s",
                    it2->second->getStorageName().c_str(),
                    it2->second->getStudyUid().c_str(),
                    it2->second->getStudyDetails().c_str(),
                    epoch2localtime_str(static_cast<time_t>(it2->second->getDelayTime() / 1000)).c_str());
            }
        }
    }
    else
    {
        // no such destination, well, just add new destination and insert new study
        QueueDestination* dest
            = new QueueDestination(study->getDestinationUid(), getDestinationMaxSenders(study->getDestinationUid()));
        chainLog(dest);
        dest->getPenalty(*study);
        dest->items[study->getHashUid()] = study.get();
        m_destinations.emplace(study->getDestinationUid(), dest);
        makeTaskIndex(*study);
        m_indexed_tasks[study->getIndex()] = study.get();

        auto wanted_insert_pos = std::lower_bound(m_tasks.begin(), m_tasks.end(), study, compare);
        auto study_insert_pos = m_tasks.insert(wanted_insert_pos, std::move(study));

        uint64_t delayTime = (*study_insert_pos)->getDelayTime();
        uint64_t now = getTimeMilliseconds();

        if (delayTime)
        {
            if (delayTime > now)
            {
                _somiVLOG_WARN("Study [%s:%s:%s] was added to queue but delayed until %s (%lld)",
                    (*study_insert_pos)->getStorageName().c_str(),
                    (*study_insert_pos)->getStudyUid().c_str(),
                    (*study_insert_pos)->getStudyDetails().c_str(),
                    epoch2localtime_str(static_cast<time_t>(delayTime / 1000)).c_str(),
                    static_cast<long long>(delayTime / 1000));
            }
            else
            {
                _somiVLOG_WARN("Skipping study [%s:%s:%s] delay params ( less than now ) %s (%lld) < %s, (%lld)",
                    (*study_insert_pos)->getStorageName().c_str(),
                    (*study_insert_pos)->getStudyUid().c_str(),
                    (*study_insert_pos)->getStudyDetails().c_str(),
                    epoch2localtime_str(static_cast<time_t>(delayTime / 1000)).c_str(),
                    static_cast<long long>(delayTime / 1000),
                    epoch2localtime_str(static_cast<time_t>(now / 1000)).c_str(),
                    static_cast<long long>(now / 1000));
            }
        }
    }

    return true;
}

// return study to routing queue
bool RoutingQueue::backStudy(std::unique_ptr<QueueItem> study)
{
    // ищем контейнер содержащий статистику по направлению маршрутизации
    auto it = m_destinations.find(study->getDestinationUid());
    if (it != m_destinations.end())
    {
        // контейнер есть, ищем в нём ссылку на задачу
        QueueDestination* dest = it->second.get();
        auto it1 = dest->items.find(study->getHashUid());
        if (it1 == dest->items.end())
        {
            // исследование не зарегистрировано, добавляем
            dest->getPenalty(*study);
            dest->items[study->getHashUid()] = study.get();
            makeTaskIndex(*study);
            m_indexed_tasks[study->getIndex()] = study.get();
        }
    }
    else
    {
        // новое направление, статистики ещё нет
        QueueDestination* dest
            = new QueueDestination(study->getDestinationUid(), getDestinationMaxSenders(study->getDestinationUid()));
        chainLog(dest);
        dest->getPenalty(*study);
        dest->items[study->getHashUid()] = study.get();
        m_destinations.emplace(study->getDestinationUid(), dest);
        makeTaskIndex(*study);
        m_indexed_tasks[study->getIndex()] = study.get();
    }

    // возвращаем задачу в общую очередь
    m_tasks.insert(std::lower_bound(m_tasks.begin(), m_tasks.end(), study, compare), std::move(study));

    return true;
}

bool RoutingQueue::addSentStudy(std::unique_ptr<QueueItem> study)
{
    m_sent_studies[study->getDestinationUid()][study->getHashUid()] = std::move(study);

    return true;
}

bool RoutingQueue::checkPenalties()
{
    uint64_t uptime = getUpTimeSeconds();

    if ((uptime - m_lastCheckPenalties) < INTERVAL_CHECK_PENALTIES)
        return true;

    m_lastCheckPenalties = uptime;

    for (auto it1 = m_destinations.begin(); it1 != m_destinations.end(); it1++)
    {
        QueueDestination* dest = it1->second.get();

        double pt = dest->getPenaltyTransition();

        if (pt < 0.0)
        {
            if (pt <= -1.0)
            {
                _somiVLOG_WARN("Destination %s penalties cleaned!", dest->getUID().c_str());

                if (!getRouteManager()->getEntry(dest->getUID(),
                        []([[maybe_unused]] const auto& entry_index, const auto& entry)
                        {
                            if (entry.dstAddress.size())
                                getIPCMessenger()->notifyDestinationStatus(false, entry.uid, entry.dstAddress.front());
                        }))
                {
                    getAES()->getRemoteAEManager()->getEntry(dest->getUID(),
                        []([[maybe_unused]] const auto& entry_index, const auto& entry)
                        {
                            getIPCMessenger()->notifyDestinationStatus(false, entry.uid, entry.address);
                        });
                }
            }
            else
            {
                _somiVLOG_WARN("Destination %s penalties lowered (delta is %f)!", dest->getUID().c_str(), pt);
            }
        }
        else if (pt > 0.0)
        {
            if (pt >= 1.0)
            {
                _somiVLOG_WARN("Destination %s received the maximum penalty!", dest->getUID().c_str());

                // check if destination is route

                if (!getRouteManager()->getEntry(dest->getUID(),
                        []([[maybe_unused]] const auto& entry_index, const auto& entry)
                        {
                            if (entry.dstAddress.size())
                                getIPCMessenger()->notifyDestinationStatus(true, entry.uid, entry.dstAddress.front());

#if 0
                                                             if (routeEntry->switchChannel())
                                                                 {
                                                                     _somiVLOG_WARN("Route path [%s, %d] confirmed switch to %s channel [%s], for now we can reset penalty", dest->getUID().c_str(), routeEntry->get_routeIndex(),
                                                                             routeEntry->getActiveChannel() ? "main" : "main", routeEntry->get_channelDstAddress().toString().c_str());
                                                                     dest->reset();
                                                                     dest->setActiveChannel(routeEntry->getActiveChannel());
                                                                 }
                                                                 else
                            {
                                _somiVLOG_WARN("Route path [%s, %d] does not have working backup channels, applying maximum penalty to the destination tasks", dest->getUID().c_str(), routeEntry->get_routeIndex());
                                }
#endif
                        }))
                {
                    getAES()->getRemoteAEManager()->getEntry(dest->getUID(),
                        []([[maybe_unused]] const auto& entry_index, const auto& entry)
                        {
                            getIPCMessenger()->notifyDestinationStatus(true, entry.uid, entry.address);
                        });
                }
            }
            else
            {
                _somiVLOG_WARN("Destination %s penalty rised (delta is %f)!", dest->getUID().c_str(), pt);
            }
        }
        dest->getPenalties();
    }

    // resort queue
    std::sort(m_tasks.begin(), m_tasks.end(), compare);

    return true;
}

bool RoutingQueue::checkExpiredStudies()
{
    uint64_t uptime = getUpTimeSeconds();

    if ((uptime - m_lastCheckExpiredStudies) < INTERVAL_CHECK_EXPIRED_STUDIES)
        return true;

    m_lastCheckExpiredStudies = uptime;

    uint64_t now = getTimeMilliseconds();

    for (auto it = m_tasks.begin(); it != m_tasks.end();)
    {
        if ((*it)->getExpirationDate() > now)
        {
            it++;
            continue;
        }

        // study is expired, close and remove it from the queue

        // move data to local smart pointer, it will be destroyed automatically
        std::unique_ptr<QueueItem> task(std::move(*it));

        // remove task from the queue
        it = m_tasks.erase(it);

        const QueueItem* candidate = task.get();

        // 1. remove reference to task from internal structures
        removeStudy(*task);

        // 2. update storage database
        std::shared_ptr<SomiStorage> storage;

        // request access to storage
        storage = getStorageManager()->getStorageByUID(candidate->getStorageUid());
        if (!storage)
        {
            _somiVLOG_ERR("Can't get storage entry #%s", candidate->getStorageUid().c_str());
            _somiVLOG_WARN("Removing expired study task %s", candidate->getStudyUid().c_str());
            continue;
        }

        // request access to study
        SomiStorageStudy* study = storage->getStudy(candidate->getStudyUid(), true);
        if (!study)
        {
            _somiVLOG_ERR("Can't get study object #%s", candidate->getStudyUid().c_str());
            _somiVLOG_WARN("Removing expired study task %s", candidate->getStudyUid().c_str());
            continue;
        }

        SomiStorageItemLocker studyLocker(study, true, true, true);

        // report results according to the task type
        if (candidate->getIsRouting())
        {
            _somiVLOG_WARN("Removing expired study 'auto route' task %s:%s->%s",
                candidate->getStorageName().c_str(),
                candidate->getStudyUid().c_str(),
                candidate->getDestinationUid().c_str());
            storage->closeStudyRoutePath(*study, candidate->getDestinationUid(), "expired");
            storage->updateStudyDbRecord(*study);
            storage->updateStudyDbRouteInfo(*study, candidate->getDestinationUid(), "expired");
        }
        else
        {
            _somiVLOG_WARN("Removing expired study 'manual send' task %s:%s->%s",
                candidate->getStorageName().c_str(),
                candidate->getStudyUid().c_str(),
                candidate->getDestinationUid().c_str());
            study->closeSendPath(candidate->getDestinationUid(), candidate->getLogUid(), "expired");
            storage->updateStudyDbRecord(*study);
            // TODO: storage->updateStudyDbRouteInfo(candidate->getStudyUid(), *study, "expired");
        }
    }

    return true;
}

bool RoutingQueue::checkCancelledStudies()
{
    for (auto it = m_tasks.begin(); it != m_tasks.end();)
    {
        if (!(*it)->isCancelled())
        {
            it++;
            continue;
        }

        // study is expired, close and remove it from the queue

        // move data to local smart pointer, it will be destroyed automatically
        std::unique_ptr<QueueItem> task(std::move(*it));

        // remove task from the queue
        it = m_tasks.erase(it);

        const QueueItem* candidate = task.get();

        // 1. remove reference to task from internal structures
        removeStudy(*task);

        // 2. update storage database
        std::shared_ptr<SomiStorage> storage;

        // request access to storage
        storage = getStorageManager()->getStorageByUID(candidate->getStorageUid());
        if (!storage)
        {
            _somiVLOG_ERR("Can't get storage entry #%s", candidate->getStorageUid().c_str());
            _somiVLOG_WARN("Removing cancelled study task %s", candidate->getStudyUid().c_str());
            continue;
        }

        // request access to study
        SomiStorageStudy* study = storage->getStudy(candidate->getStudyUid(), true);
        if (!study)
        {
            _somiVLOG_ERR("Can't get study object #%s", candidate->getStudyUid().c_str());
            _somiVLOG_WARN("Removing cancelled study task %s", candidate->getStudyUid().c_str());
            continue;
        }

        SomiStorageItemLocker studyLocker(study, true, true, true);

        // report results according to the task type
        if (candidate->getIsRouting())
        {
            _somiVLOG_WARN("Removing cancelled study 'auto route' task %s:%s->%s",
                candidate->getStorageName().c_str(),
                candidate->getStudyUid().c_str(),
                candidate->getDestinationUid().c_str());

            storage->closeStudyRoutePath(*study, candidate->getDestinationUid(), "CANCELLED");
            storage->updateStudyDbRecord(*study);
            storage->updateStudyDbRouteInfo(*study, candidate->getDestinationUid(), "CANCELLED");
        }
        else
        {
            _somiVLOG_WARN("Removing cancelled study 'manual send' task %s:%s->%s",
                candidate->getStorageName().c_str(),
                candidate->getStudyUid().c_str(),
                candidate->getDestinationUid().c_str());

            study->closeSendPath(candidate->getDestinationUid(), candidate->getLogUid(), "CANCELLED");
            storage->updateStudyDbRecord(*study);
        }
    }

    return true;
}

bool RoutingQueue::checkSentStudies()
{
    uint64_t uptime = getUpTimeSeconds();

    auto intervalCheckRouted = getCheckRoutedInterval();

    if ((uptime - m_lastCheckSentStudies) < intervalCheckRouted)
        return true;

    for (auto it1 = m_sent_studies.begin(); it1 != m_sent_studies.end(); it1++)
    {
        for (auto it2 = it1->second.begin(); it2 != it1->second.end();)
        {
            if ((uptime - it2->second->getLastChangeTime()) > intervalCheckRouted || it2->second->isComplete())
            {
                // move data to local smart pointer, it will be destroyed automatically
                std::unique_ptr<QueueItem> task(std::move(it2->second));

                const QueueItem* candidate = task.get();

                // remove task from the list of sent
                it2 = it1->second.erase(it2);

                // yarrr! study routed
                std::shared_ptr<SomiStorage> storage;

                storage = getStorageManager()->getStorageByUID(candidate->getStorageUid());
                if (!storage)
                {
                    _somiVLOG_ERR("Can't get storage entry #%s", candidate->getStorageUid().c_str());
                    _somiVLOG_WARN("Removing finished study %s from 'routed' candidates", candidate->getStudyUid().c_str());
                    continue;
                }

                SomiStorageStudy* study = storage->getStudy(candidate->getStudyUid(), true);
                if (!study)
                {
                    _somiVLOG_ERR("Can't get study object #%s", candidate->getStudyUid().c_str());
                    _somiVLOG_WARN("Removing finished study %s from 'routed' candidates", candidate->getStudyUid().c_str());
                    continue;
                }
                SomiStorageItemLocker studyLocker(study, true, true, true);

                storage->closeStudyRoutePath(*study, candidate->getDestinationUid(), "ok");
                storage->updateStudyDbRecord(*study);
                storage->updateStudyDbRouteInfo(*study, candidate->getDestinationUid(), "ok");
            }
            else
            {
                it2++;
            }
        }
    }

    m_lastCheckSentStudies = uptime;

    return true;
}

bool RoutingQueue::updateDestinationsMaxSenders()
{
    uint64_t uptime = getUpTimeSeconds();
    if (uptime < m_nextCheckMaxSenders)
        return true;

    // check maximum number of destination senders every 7 secs
    m_nextCheckMaxSenders = uptime + 7;

    std::map<std::string, int> max_senders;

    for (auto it = m_destinations.begin(); it != m_destinations.end(); it++)
    {
        const QueueDestination* dest = it->second.get();

        max_senders.insert({ dest->getUID(), getDestinationMaxSenders(dest->getUID()) });
    }

    for (auto it = m_destinations.begin(); it != m_destinations.end(); it++)
    {
        QueueDestination* dest = it->second.get();

        auto its = max_senders.find(dest->getUID());
        if (its != max_senders.end())
            dest->setMaxSenders(its->second);
    }

    return true;
}

int RoutingQueue::getDestinationMaxSenders(std::string uid) const
{
    int max_senders = -1;

    somi::net::Address addr;

    if (getRouteManager()->getEntry(uid,
            [&addr]([[maybe_unused]] const auto& entry_index, const auto& entry)
            {
                if (entry.dstAddress.size())
                    addr = entry.dstAddress.front();
            }))
    {
        getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
            addr,
            [&uid]([[maybe_unused]] const auto& entry_index, const auto& entry)
            {
                uid = entry.uid;
            });
    }

    getAES()->getRemoteAEManager()->getEntry(uid,
        [&max_senders]([[maybe_unused]] const auto& entry_index, const auto& entry)
        {
            max_senders = entry.maxConcurrentConnections;
        });

    return max_senders;
}

// обновление статистики очереди
void RoutingQueue::updateStatusTable()
{
    uint64_t uptime = getUpTimeSeconds();

    if (uptime < m_nextUpdateStatusTable)
        return;

    m_nextUpdateStatusTable = uptime + ROUTE_QUEUE_STATUS_TABLE_UPDATE_INTERVAL;

    std::vector<QueueStatusItem> list;

    {
        auto locker = acquireManagerReadLock();
        std::transform(m_tasks.cbegin(),
            m_tasks.cend(),
            std::back_inserter(list),
            [](const auto& task)
            {
                return *task;
            });
    }

    {
        std::unique_lock locker(m_theStatusMutex);
        m_status_table = std::move(list);
    }

    uint64_t ust_end = getUpTimeSeconds();
    if ((ust_end - uptime) > 5)
    {
        _somiVLOG_WARN("Queue status table update took %d seconds!", static_cast<int>(ust_end - uptime));
    }
}

// проходим по очереди работ и забираем результаты у завершившихся
// помещая их в соответствующие их статусу контейнеры очереди маршрутизации
void RoutingQueue::takeDataFromCompletedTasks()
{
    // используем неблокирующий метод
    somi::manager::enumWorkers(
        [this](auto& worker_) -> bool
        {
            QueueWorker& w = static_cast<QueueWorker&>(worker_);

            if (w.isWorkDone())
            {
                QW_WORK_STATUS status = w.getWorkStatus();
                int worker_send_channel = w.getChannel();
                uint64_t worker_cid = w.getLogChainId();
                std::string statusStr = w.getWorkStatusStr();

                // grab task from the finished worker
                std::unique_ptr<QueueItem> queueItemPtr = std::move(w.getQueueItemPtr());

                DEFINE_LOCAL_LOG(cid_log);
                chainLog(LOCAL_LOG(cid_log));
                LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(worker_cid));

                queueItemPtr->setStatus(qisWaiting);
                _somiVLLOG_INFO(cid_log,
                    "Finishing routing study %s, route path %s, status \"%s\" (%d)",
                    queueItemPtr->getStudyUid().c_str(),
                    queueItemPtr->getDestinationUid().c_str(),
                    statusStr.c_str(),
                    static_cast<int>(status));

                switch (status)
                {
                    case QWS_PARTIALLYFINISHED:
                    case QWS_FINISHED:
                    {
                        auto it = m_destinations.find(queueItemPtr->getDestinationUid());
                        if (it != m_destinations.end())
                        {
                            QueueDestination* dest = it->second.get();
                            // report successful connection
                            if (dest)
                                dest->report(worker_send_channel, true);
                        }
                    }
                    break;
                    case QWS_TRANSFERFAILED:  // ?
                    case QWS_TIMEOUT:         // ?
                    case QWS_CANTREQUESTASSOC:
                    case QWS_CANTCREATEASSOC:
                    {
                        auto it = m_destinations.find(queueItemPtr->getDestinationUid());
                        if (it != m_destinations.end())
                        {
                            QueueDestination* dest = it->second.get();
                            // report about failed (no connection to device?) event
                            if (dest)
                                dest->report(worker_send_channel, false);
                        }
                    }
                    break;
                    default:
                        break;
                }

                switch (status)
                {
                    case QWS_DATANOTFOUND:
                        // mb set study as routed ?
                        // remove task from the queue
                        removeStudy(*queueItemPtr);
                        break;
                    case QWS_ONPAUSE:
                    case QWS_FINISHED:
                    case QWS_CANCELLED:
                        // switch to "next" routing delay
                        queueItemPtr->setFirstAttempt(false);
                        if (!queueItemPtr->isOnPause())
                        {
                            if ((!queueItemPtr->getIsRouting() || queueItemPtr->isCancelled()))
                            {
                                // study was manually sent or routing is cancelled, close it immediatelly and remove from the
                                // queue
                                std::shared_ptr<SomiStorage> storage;
                                SomiStorageStudy* study = NULL;

                                storage = getStorageManager()->getStorageByUID(queueItemPtr->getStorageUid());
                                if (storage)
                                {
                                    study = storage->getStudy(queueItemPtr->getStudyUid(), true);
                                    if (study)
                                    {
                                        SomiStorageItemLocker studyLocker(study, true, true, true);

                                        if (!queueItemPtr->getIsRouting())
                                        {
                                            study->closeSendPath(queueItemPtr->getDestinationUid(),
                                                queueItemPtr->getLogUid(),
                                                status == QWS_CANCELLED ? "CANCELLED" : "ok");
                                        }
                                        else
                                        {
                                            storage->closeStudyRoutePath(
                                                *study, queueItemPtr->getDestinationUid(), "CANCELLED");
                                            storage->updateStudyDbRecord(*study);
                                            storage->updateStudyDbRouteInfo(
                                                *study, queueItemPtr->getDestinationUid(), "CANCELLED");
                                        }
                                    }
                                    else
                                    {
                                        _somiVLOG_ERR("Can't get study object #%s", queueItemPtr->getStudyUid().c_str());
                                    }
                                }
                                else
                                {
                                    _somiVLOG_ERR("Can't get storage entry #%s", queueItemPtr->getStorageUid().c_str());
                                }
                                removeStudy(*queueItemPtr);
                            }
                            else
                            {
                                // Okay, move finished study to "list of routed candidates"
                                if (queueItemPtr->getLastAttemptTime() > queueItemPtr->getLastChangeTime())
                                {
                                    // no new objects is received for this study, so, move it to list of candidates to "routed"
                                    // status
                                    removeStudy(*queueItemPtr);
                                    addSentStudy(std::move(queueItemPtr));
                                }
                                else
                                {
                                    // list of study objects is updated
                                    // return task back to queue
                                    backStudy(std::move(queueItemPtr));
                                }
                            }
                        }
                        else
                        {
                            // task is onj pause, return it back to queue
                            backStudy(std::move(queueItemPtr));
                        }
                        break;
                    case QWS_NOROUTETOHOST:
                        // remove study from the queue
                        removeStudy(*queueItemPtr);
                        break;
                    case QWS_WAITING:
                    default:
                        // switch to "next" routing delay
                        queueItemPtr->setFirstAttempt(false);
                        // return study back to queue
                        backStudy(std::move(queueItemPtr));
                }
            }
            return true;
        });
}

// порождение работника для исполнения первой подходящей задачи маршрутизации
// код функции имеет исключительные права на очередь
std::unique_ptr<somi::worker> RoutingQueue::makeNextWorker(somi::worker::worker_id_t worker_id)
{
    if (m_tasks.empty())
        return nullptr;

    auto maxSenders = getMaxSenders();

    if (somi::manager::numActiveWorkers() > maxSenders)
        return nullptr;

    // собираем данные о количестве активных посылателей для каждого направления
    std::unordered_map<std::string, int> dest_stat;
    somi::manager::enumWorkers(
        [&dest_stat](const auto& worker_) -> bool
        {
            const QueueWorker& w = static_cast<const QueueWorker&>(worker_);

            if (!w.isWorkDone())
            {
                // count senders per destination
                const QueueItem* queueItemPtr = w.getQueueItemPtrConst().get();
                std::unordered_map<std::string, int>::iterator it = dest_stat.find(queueItemPtr->getDestinationUid());
                if (it != dest_stat.end())
                {
                    (*it).second++;
                }
                else
                {
                    dest_stat[queueItemPtr->getDestinationUid()] = 1;
                }
            }
            return true;
        });

    uint64_t uptime = getUpTimeSeconds();
    uint64_t currentAttemptTime = getTimeMilliseconds();

    auto itstudy = m_tasks.begin();

    while (itstudy != m_tasks.end())
    {
        int max_dest_senders = -1;
        int cur_dest_senders = 0;

        const QueueItem* study = itstudy->get();

        auto it1 = m_destinations.find(study->getDestinationUid());
        if (it1 != m_destinations.end())
        {
            const QueueDestination* dest = it1->second.get();
            max_dest_senders = dest->getMaxSenders();
        }
        auto it2 = dest_stat.find(study->getDestinationUid());
        if (it2 != dest_stat.end())
        {
            cur_dest_senders = it2->second;
        }
        if (study->getStatus() != qisSending && !study->isCancelled() && !study->isOnPause()
            && (uptime - study->getLastAttemptTime())
                > (study->isFirstAttempt() ? getFirstAttemptDelay() : getNextAttemptDelay())
            && study->getExpirationDate() > currentAttemptTime && study->getDelayTime() < currentAttemptTime
            && (max_dest_senders < 0 || cur_dest_senders < max_dest_senders))
            break;

        itstudy++;
    }

    if (itstudy == m_tasks.end())
        // no good studies to route at the moment
        return nullptr;

    QueueItem* study = itstudy->get();

    int recommended_channel = -1;

    auto it_chan = m_destinations.find(study->getDestinationUid());
    if (it_chan != m_destinations.end())
    {
        recommended_channel = it_chan->second->getWorkerChannel();
    }

    study->setLastAttemptTime();
    study->setStatus(qisSending);

    std::unique_ptr<QueueWorker> worker_ = std::make_unique<QueueWorker>(worker_id, std::move(*itstudy), recommended_channel);

    // прибавляем новый элемент к статистике активных посылок направления
    std::unordered_map<std::string, int>::iterator it = dest_stat.find(study->getDestinationUid());
    if (it != dest_stat.end())
    {
        (*it).second++;
    }
    else
    {
        dest_stat[study->getDestinationUid()] = 1;
    }
    m_tasks.erase(itstudy);

    return worker_;
}

void RoutingQueue::manage()
{
    {
        auto locker = acquireManagerWriteLock();

        // забираем данные и статистику из завершившихся задач
        takeDataFromCompletedTasks();

        // если был установлен признак отмены заданий
        if (m_has_cancelled_items)
        {
            // выполняем действия по отмене отмеченных заданий маршрутизации
            checkCancelledStudies();
            m_has_cancelled_items = false;
        }

        // устанавливаем максимальное количество отправителей для всех направлений
        updateDestinationsMaxSenders();

        // check and expire sent studies
        checkSentStudies();

        // now check expired tasks
        checkExpiredStudies();

        checkPenalties();

        dumpQueue();
    }

    // переносим входящие запросы на маршрутизацию в основной список заданий
    {
        std::unique_lock locker(m_incomingMutex);
        for (auto& p : m_incomings)
        {
            addStudy(std::move(p));
        }
        m_incomings.clear();
    }

    // обновление статистики для внешних клиентов
    updateStatusTable();

    // чистка завершившихся задач и генерация новых
    somi::parallel::activemanager::manage();
}

void RoutingQueue::cancelRoute(unsigned long rqIndex)
{
    auto locker = acquireManagerWriteLock();

    std::map<unsigned long, QueueItem*>::iterator it = m_indexed_tasks.find(rqIndex);
    if (it != m_indexed_tasks.end())
    {
        QueueItem* task = (*it).second;

        if (task)
        {
            _somiVLOG_WARN("Cancelling task %s(%s):%s(%lu,%lu):[%s:%s:%s]",
                task->getStorageName().c_str(),
                task->getStorageUid().c_str(),
                task->getDestinationUid().c_str(),
                task->getRouteIndex(),
                task->getRemoteIndex(),
                task->getStudyUid().c_str(),
                task->getSeriesUid().c_str(),
                task->getObjectUid().c_str());
            task->cancel();
            m_has_cancelled_items = true;
        }
    }
    else
    {
        _somiVLOG_WARN("Failed to cancel routing task %lu!", rqIndex);
    }
}

void RoutingQueue::pauseRoute(unsigned long rqIndex)
{
    auto locker = acquireManagerWriteLock();

    std::map<unsigned long, QueueItem*>::iterator it = m_indexed_tasks.find(rqIndex);
    if (it != m_indexed_tasks.end())
    {
        QueueItem* task = (*it).second;

        if (task)
        {
            _somiVLOG_WARN("Pausing task %s(%s):%s(%lu,%lu):[%s:%s:%s]",
                task->getStorageName().c_str(),
                task->getStorageUid().c_str(),
                task->getDestinationUid().c_str(),
                task->getRouteIndex(),
                task->getRemoteIndex(),
                task->getStudyUid().c_str(),
                task->getSeriesUid().c_str(),
                task->getObjectUid().c_str());
            task->pause();
        }
    }
    else
    {
        _somiVLOG_WARN("Failed to pause routing task %lu!", rqIndex);
    }
}

void RoutingQueue::resumeRoute(unsigned long rqIndex)
{
    auto locker = acquireManagerWriteLock();

    std::map<unsigned long, QueueItem*>::iterator it = m_indexed_tasks.find(rqIndex);
    if (it != m_indexed_tasks.end())
    {
        QueueItem* task = (*it).second;

        if (task)
        {
            _somiVLOG_WARN("Resuming task %s(%s):%s(%lu,%lu):[%s:%s:%s]",
                task->getStorageName().c_str(),
                task->getStorageUid().c_str(),
                task->getDestinationUid().c_str(),
                task->getRouteIndex(),
                task->getRemoteIndex(),
                task->getStudyUid().c_str(),
                task->getSeriesUid().c_str(),
                task->getObjectUid().c_str());
            task->resume();
        }
    }
    else
    {
        _somiVLOG_WARN("Failed to resume routing task %lu!", rqIndex);
    }
}

void RoutingQueue::set_priority(unsigned long rqIndex, unsigned int new_priority)
{
    auto locker = acquireManagerWriteLock();

    std::map<unsigned long, QueueItem*>::iterator it = m_indexed_tasks.find(rqIndex);
    if (it != m_indexed_tasks.end())
    {
        QueueItem* task = (*it).second;

        if (task)
        {
            _somiVLOG_WARN("Updating task %s(%s):%s(%lu,%lu):[%s:%s:%s] priority %u",
                task->getStorageName().c_str(),
                task->getStorageUid().c_str(),
                task->getDestinationUid().c_str(),
                task->getRouteIndex(),
                task->getRemoteIndex(),
                task->getStudyUid().c_str(),
                task->getSeriesUid().c_str(),
                task->getObjectUid().c_str(),
                new_priority);

            task->set_priority(new_priority);
        }
    }
    else
    {
        _somiVLOG_WARN("Failed to resume routing task %lu!", rqIndex);
    }
}

void RoutingQueue::set_destination(unsigned long rqIndex, int new_destination)
{
    auto locker = acquireManagerWriteLock();

    std::map<unsigned long, QueueItem*>::iterator it = m_indexed_tasks.find(rqIndex);
    if (it != m_indexed_tasks.end())
    {
        QueueItem* task = (*it).second;

        if (task)
        {
            _somiVLOG_WARN("Updating task %s(%s):%s(%lu,%lu):[%s:%s:%s]",
                task->getStorageName().c_str(),
                task->getStorageUid().c_str(),
                task->getDestinationUid().c_str(),
                task->getRouteIndex(),
                task->getRemoteIndex(),
                task->getStudyUid().c_str(),
                task->getSeriesUid().c_str(),
                task->getObjectUid().c_str());

            task->set_destination(new_destination);
        }
    }
    else
    {
        _somiVLOG_WARN("Failed to resume routing task %lu!", rqIndex);
    }
}

void RoutingQueue::getStatusTable(std::vector<QueueStatusItem>& list) const
{
    std::shared_lock locker(m_theStatusMutex);

    list = m_status_table;
}

void RoutingQueue::getPathStatusTable(std::vector<QueuePathStatusItem>& list) const
{
    list.clear();

    std::shared_lock locker(m_theStatusMutex);

    for (const auto& i : m_status_table)
    {
        auto find_it = std::find_if(list.begin(),
            list.end(),
            [&i](const auto& j)
            {
                return i.getRouteIndex() == j.getRouteIndex() && i.getRemoteIndex() == j.getSendIndex()
                    && i.getDestinationAddress().matches(j.getDstAddress());
            });

        if (find_it != list.end())
        {
            find_it->incQueueSize(1);
        }
        else
        {
            char penalty_str[16];

            sprintf(penalty_str, "%0.1f", i.getPenalty());
            list.emplace_back(i.getIndex(), i.getRouteIndex(), i.getRemoteIndex(), i.getDestinationAddress(), penalty_str, 1);
        }
    }
}

void dumpQueueItem(std::ostream& out, const QueueItem& item)
{
    if (item.getStatus() == qisSending)
    {
        out << "sending\t";
    }
    else
    {
        out << "waiting\t";
    }
    out << item.getHashUid() << "\t";
    out << item.getNumImages() << "\t" << item.getNumSentImages() << "\t";
    out << item.getTimeAdded() << "\t";
    out << std::endl;
}

void RoutingQueue::dumpQueue()
{
    uint64_t uptime = getUpTimeSeconds();

    if (uptime - m_lastDump >= INTERVAL_DUMP_QUEUE)
    {
        std::string fileName = getLogsPath() + "queue.dmp";

        std::fstream fs(fileName, std::ios::out | std::ios::trunc);

        if (fs)
        {
            // вызываем неблокирующий метод
            somi::manager::enumWorkers(
                [&fs](const auto& worker_) -> bool
                {
                    const QueueWorker& w = static_cast<const QueueWorker&>(worker_);

                    const QueueItem* study = reinterpret_cast<const QueueItem*>((w.getQueueItemPtrConst().get()));
                    if (study)
                        dumpQueueItem(fs, *study);
                    return true;
                });

            for (const auto& task : m_tasks)
            {
                dumpQueueItem(fs, *task);
            }
        }

        m_lastDump = uptime;
    }
}

unsigned int RoutingQueue::getTimeToExpire()
{
    return getPropertiesManager()->persistence().get_routeTime2Expire().get().routeTime2Expire;
}

unsigned int RoutingQueue::getFirstAttemptDelay()
{
    return getPropertiesManager()->persistence().get_routeFirstAttemptDelay().get().routeFirstAttemptDelay;
}

unsigned int RoutingQueue::getNextAttemptDelay()
{
    return getPropertiesManager()->persistence().get_routeNextAttemptDelay().get().routeNextAttemptDelay;
}

unsigned int RoutingQueue::getCheckRoutedInterval()
{
    return getPropertiesManager()->persistence().get_routeCheckRoutedInterval().get().routeCheckRoutedInterval;
}

unsigned int RoutingQueue::getMaxSenders()
{
    return getPropertiesManager()->persistence().get_routeNumberOfSenders().get().routeNumberOfSenders;
}

size_t RoutingQueue::getQueueSize() const
{
    std::shared_lock locker(m_theStatusMutex);

    return m_status_table.size();
}

}
}
