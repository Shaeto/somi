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

#include <somi/globals.h>
#include <somi/logfactory.h>
#include <somi/storages.h>
#include <somi/queues.h>
#include <somi/messenger.h>
#include <somi/process.h>
#include <somi/utils/utils.h>
#include <somi/ipcevent.h>
#include <somi/dataobj.h>
#include <somi/dcmquery.h>
#include <somi/xmlRead.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <stdint.h>
#include <somi/dsi.h>
#include <somi/enums.h>
#include <somi/global_logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/storagebase.h>
#include <somi/worker.h>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class DcmDataset;
class DcmFileFormat;

SomiDataProcessorTask::SomiDataProcessorTask()
{
    m_exec_time = getUpTimeSeconds();
}

SomiDataProcessorTask::~SomiDataProcessorTask()
{
}

uint64_t SomiDataProcessorTask::getExecTime() const
{
    return m_exec_time;
}

const std::string& SomiDataProcessorTask::getTaskUID() const
{
    return m_task_uid;
}

class _deStudyCompleteTask : public SomiDataProcessorTask
{
public:
    _deStudyCompleteTask(const std::string& storageName, const std::string& studyUid, const std::string& accnum, int eventType)
    : m_storageName(storageName)
    , m_studyUid(studyUid)
    , m_accnum(accnum)
    , m_eventType(eventType)
    {
        (void) m_eventType;

        m_exec_time = getUpTimeSeconds() + static_cast<uint64_t>((eventType > 0) ? eventType : 0);
        m_task_uid = "complete-" + m_storageName + "-" + m_studyUid;
    }

    bool execute() override
    {
        auto storage = getStorageManager()->getStorageByName(m_storageName);

        if (!storage)
            return false;

        if (m_studyUid.length())
        {
            SomiStorageStudy* study = storage->getStudy(m_studyUid, true);

            if (!study)
            {
                _somiVLOG_ERR("Unable to write-lock study %s:%s", m_storageName.c_str(), m_studyUid.c_str());
                return false;
            }

            SomiStorageItemLocker study_lock(study, true, true, true);

            // study->setComplete();
            storage->setCompleteStudy(*study);

            somi::net::Address local_addr;
            somi::net::Address src_addr;

            study->getLocalAE(local_addr);
            study->getSourceAE(src_addr, 0);

            std::unique_ptr<SomiStorageImage> imu = study->allocImage(false, "", false);
            DcmFileFormat* dff;

            if (imu && (dff = imu->getDicom()))
            {
                somi::data::object mo(dff);

                if (getIPCMessenger())
                {
                    getIPCMessenger()->notifyCompleteStudy(somi::net::DicomSession(0, src_addr, local_addr),
                        m_studyUid,
                        m_storageName,
                        study->getNumImages(),
                        &mo);
                }
            }

            std::string storageUid = storage->getUid();

            study_lock.unlock(true);

            getQueueManager()->updateStudy(m_storageName, storageUid, m_studyUid, "", "", true);
        }
        else if (m_accnum.length())
        {
            deDicomQuery q;

            somi::dsi::node obj;
            std::list<std::pair<std::string, std::string>> result;
            bool sorted, matched;

            obj.add(0x00080050, m_accnum);

            if (storage->cfind(q, STUDY_ROOT, STUDY_LEVEL, obj, result, sorted, matched))
            {
                std::string studyUID;

                for (const auto& w : result)
                {
                    studyUID = w.first;
                    // std::string imageUID = w.second;

                    SomiStorageStudy* study = storage->getStudy(studyUID, true);

                    if (!study)
                    {
                        _somiVLOG_ERR("Unable to write-lock study %s:%s", m_storageName.c_str(), studyUID.c_str());
                        continue;
                    }

                    SomiStorageItemLocker study_lock(study, true, true, true);

                    // study->setComplete();
                    storage->setCompleteStudy(*study);

                    somi::net::Address local_addr;
                    somi::net::Address src_addr;

                    study->getLocalAE(local_addr);
                    study->getSourceAE(src_addr, 0);

                    std::unique_ptr<SomiStorageImage> imu = study->allocImage(false, "", false);
                    DcmFileFormat* dff;

                    if (imu && (dff = imu->getDicom()))
                    {
                        somi::data::object mo(dff);

                        if (getIPCMessenger())
                        {
                            getIPCMessenger()->notifyCompleteStudy(somi::net::DicomSession(0, src_addr, local_addr),
                                m_studyUid,
                                m_storageName,
                                study->getNumImages(),
                                &mo);
                        }
                    }
                }

                std::string storageUid = storage->getUid();

                for (const auto& w : result)
                {
                    studyUID = w.first;
                    // imageUID = w.second;

                    getQueueManager()->updateStudy(m_storageName, storageUid, studyUID, "", "", true);
                }
            }
            else
            {
                _somiVLOG_ERR(
                    "Failed to search studies by accession number %s in storage %s", m_accnum.c_str(), m_storageName.c_str());
            }
        }
        else
        {
            _somiLOG_ERR("study uid or accnum is not provided");
            return false;
        }

        return true;
    }

protected:
private:
    std::string m_storageName;
    std::string m_studyUid;
    std::string m_accnum;
    int m_eventType;
};

class _deStudyRemoveWorklist : public SomiDataProcessorTask
{
public:
    _deStudyRemoveWorklist(const std::string& storageName, const std::string& studyUid, const std::string& accnum)
    : m_storageName(storageName)
    , m_studyUid(studyUid)
    , m_accnum(accnum)
    {
        m_exec_time = getUpTimeSeconds();
        m_task_uid = "wlst-mgmt-" + m_storageName + "-" + m_studyUid;
    }

    bool execute() override
    {
        if (!m_studyUid.length() && !m_accnum.length())
        {
            _somiLOG_ERR("Task requires STUDY UID or ACCNUM parameter");
            return false;
        }

        auto storage = getStorageManager()->getStorageByName(m_storageName);

        if (!storage)
            return false;

        _somiVLOG_INFO("Trying to find and remove worklist entry [storage='%s', study uid='%s' OR acc num = '%s']",
            m_storageName.c_str(),
            m_studyUid.c_str(),
            m_accnum.c_str());

        deDicomQuery qp;
        somi::dsi::node req;
        std::list<std::pair<std::string, std::string>> result;
        bool sorted = false, matched = false;

        req.create();

        if (m_studyUid.length())
        {
            req.add(0x0020000d, m_studyUid);
        }

        if (m_accnum.length())
        {
            req.add(0x00080050, m_accnum);
        }

        storage->cfind_worklist(qp, req, result, sorted, matched);
        if (matched)
        {
            somi::net::DicomSession session;
            for (const auto& i : result)
            {
                if (storage->retrieveUPS(session, i.first, req).good())
                {
                    std::string _studyUID, _accNUM;
                    somi::data::object mo(&req, NULL, false);

                    _studyUID = req.findString(0x0020000d, "unknown");
                    _accNUM = req.findString(0x00080050, "unknown");

                    if (storage->deleteUPS(session, i.first).good())
                    {
                        _somiVLOG_WARN("Worklist entry %s:%s:%s:%s is removed",
                            m_storageName.c_str(),
                            _studyUID.c_str(),
                            _accNUM.c_str(),
                            i.first.c_str());
                        getIPCMessenger()->notifyCustomEvent(
                            session, "HL7ENGINE", "DICOM-ORDER-CANCELLED", _studyUID, m_storageName, &mo);
                    }
                    else
                    {
                        _somiVLOG_WARN("Failed to remove Worklist entry %s:%s:%s:%s",
                            m_storageName.c_str(),
                            _studyUID.c_str(),
                            _accNUM.c_str(),
                            i.first.c_str());
                    }
                }
                else
                {
                    _somiVLOG_WARN("Failed to retrieve Worklist entry %s:%s:%s:%s",
                        m_storageName.c_str(),
                        m_studyUid.c_str(),
                        m_accnum.c_str(),
                        i.first.c_str());
                }
            }
        }

        return true;
    }

protected:
private:
    std::string m_storageName;
    std::string m_studyUid;
    std::string m_accnum;
};

class _deStudyRemoveStudylist : public SomiDataProcessorTask
{
public:
    _deStudyRemoveStudylist(const std::string& requestor, const std::string& storageName, const std::string& studyUid)
    : m_requestor(requestor)
    , m_storageName(storageName)
    , m_studyUid(studyUid)
    {
        m_exec_time = getUpTimeSeconds();
        m_task_uid = "slist-mgmt-" + m_storageName + "-" + m_studyUid;
    }

    bool execute() override
    {
        auto storage = getStorageManager()->getStorageByName(m_storageName);

        if (!storage)
            return false;

        _somiVLOG_INFO("Trying to find and remove studylist entry [study uid='%s']", m_studyUid.c_str());

        std::string status = "OK";
        std::string seriesUid, instanceUid;

        storage->askToDeleteStudy(m_studyUid, seriesUid, instanceUid);

        SomiIPCEvent e("DICOM-STUDY-DELETED", createGUID(), m_studyUid, status, "DICOM-DATA-PROCESSOR", m_requestor);

        getIPCMessenger()->sendMessage(e);

        return true;
    }

protected:
private:
    std::string m_requestor;
    std::string m_storageName;
    std::string m_studyUid;
};

class _deStudyUpdateDicom : public SomiDataProcessorTask
{
public:
    _deStudyUpdateDicom(const std::string& params, const std::string& recipient, const std::string& subject)
    : m_update_params(params)
    , m_subject(subject)
    , m_recipient(recipient)
    {
        m_exec_time = getUpTimeSeconds();
        m_task_uid = "study-update";
    }

    bool execute() override
    {
        std::string status = "OK";

        XmlDocument doc(m_update_params.c_str(), m_update_params.length());

        if (doc)
        {
            XmlNode root(doc);
            if (root && root.isName("somi"))
            {
                XmlNode update = root.getChildByName("update");

                while (update)
                {
                    XmlNode study = update.getChildByName("study");
                    while (study)
                    {
                        std::string studyUid = study.getAttribute("uid").c_str();
                        std::string storageName = study.getAttribute("storage").c_str();
                        std::map<std::string, _modify_commands> required_list_of_changes;

                        if (studyUid.length() && storageName.length())
                        {
                            auto storage = getStorageManager()->getStorageByName(storageName);
                            if (storage)
                            {
                                {
                                    _modify_commands study_level_changes;

                                    int num_study_level_changes = load_commands(study, study_level_changes);

                                    if (num_study_level_changes > 0)
                                    {
                                        // we have study level changes, load list of images using read/only lock
                                        SomiStorageStudy* studyEntry = storage->getStudy(studyUid, false);

                                        if (studyEntry)
                                        {
                                            SomiStorageItemLocker lock(studyEntry, false, false, true);

                                            std::vector<somi::storage::ObjectInfo> list;

                                            studyEntry->getListOfImages(list);

                                            for (const auto& n : list)
                                            {
                                                required_list_of_changes[n.uid] = study_level_changes;
                                            }
                                        }
                                    }
                                }

                                // now itetate list of changes for the instance level
                                XmlNode instance = study.getChildByName("instance");
                                while (instance)
                                {
                                    std::string instanceUid = instance.getAttribute("uid").c_str();

                                    if (instanceUid.length())
                                    {
                                        _modify_commands instance_level_changes;
                                        int num_instance_level_changes = load_commands(instance, instance_level_changes);
                                        if (num_instance_level_changes > 0)
                                        {
                                            auto icmd = required_list_of_changes.find(instanceUid);
                                            if (icmd != required_list_of_changes.end())
                                            {
                                                icmd->second += instance_level_changes;
                                            }
                                            else
                                                required_list_of_changes[instanceUid] = instance_level_changes;
                                        }
                                    }
                                    instance = instance.getNextSiblingByName();
                                }
                            }
                        }

                        if (required_list_of_changes.size())
                        {
                            auto storage = getStorageManager()->getStorageByName(storageName);
                            if (storage)
                            {
                                SomiStorageStudy* studyEntry = storage->getStudy(studyUid, true);

                                if (studyEntry)
                                {
                                    SomiStorageItemLocker lock(
                                        studyEntry, true, true, true);  // flush index on unlock, write locked, already locked
                                    for (const auto& n : required_list_of_changes)
                                    {
                                        studyEntry->updateObject(n.first,
                                            [this, &n, &storageName, &studyUid](
                                                [[maybe_unused]] const DcmDataset& dset, SomiStorageObjectUpdater& updater)
                                            {
                                                for (const auto& c : n.second.erase)
                                                {
                                                    OFCondition cond = updater.eraseDicomTag(c);
                                                    if (cond.good())
                                                    {
                                                        _somiVLOG_WARN("Object %s:%s:%s is modified: erase(%s)",
                                                            storageName.c_str(),
                                                            studyUid.c_str(),
                                                            n.first.c_str(),
                                                            c.c_str());
                                                    }
                                                    else
                                                    {
                                                        _somiVLOG_ERR("Failed to modify object %s:%s:%s : erase(%s) [%s]",
                                                            storageName.c_str(),
                                                            studyUid.c_str(),
                                                            n.first.c_str(),
                                                            c.c_str(),
                                                            cond.text());
                                                    }
                                                }
                                                for (const auto& c : n.second.modify)
                                                {
                                                    OFCondition cond = updater.modifyDicomTag(c.first, c.second);
                                                    if (cond.good())
                                                    {
                                                        _somiVLOG_WARN("Object %s:%s:%s is modified : modify(%s)='%s'",
                                                            storageName.c_str(),
                                                            studyUid.c_str(),
                                                            n.first.c_str(),
                                                            c.first.c_str(),
                                                            c.second.c_str());
                                                    }
                                                    else
                                                    {
                                                        _somiVLOG_ERR("Failed to modify object %s:%s:%s : modify(%s)='%s' [%s]",
                                                            storageName.c_str(),
                                                            studyUid.c_str(),
                                                            n.first.c_str(),
                                                            c.first.c_str(),
                                                            c.second.c_str(),
                                                            cond.text());
                                                    }
                                                }
                                                for (const auto& c : n.second.insert)
                                                {
                                                    OFCondition cond = updater.insertDicomTag(c.first, c.second);
                                                    if (cond.good())
                                                    {
                                                        _somiVLOG_WARN("Object %s:%s:%s is modified : insert(%s)='%s'",
                                                            storageName.c_str(),
                                                            studyUid.c_str(),
                                                            n.first.c_str(),
                                                            c.first.c_str(),
                                                            c.second.c_str());
                                                    }
                                                    else
                                                    {
                                                        _somiVLOG_ERR("Failed to modify object %s:%s:%s : insert(%s)='%s' [%s]",
                                                            storageName.c_str(),
                                                            studyUid.c_str(),
                                                            n.first.c_str(),
                                                            c.first.c_str(),
                                                            c.second.c_str(),
                                                            cond.text());
                                                    }
                                                }
                                                return false;
                                            });
                                    }
                                }
                            }
                        }
                        study = study.getNextSiblingByName();
                    }
                    update = update.getNextSiblingByName();
                }
            }
            else
            {
                _somiLOG_WARN("Empty update table");
                status = "FAILED to get study parameters from the xml data";
            }
        }
        else
        {
            _somiLOG_ERR("Failed to parse dicom update table");
            status = "FAILED to parse xml data";
        }

        SomiIPCEvent e("DICOM-STUDY-UPDATED", createGUID(), m_subject, status, "DICOM-DATA-PROCESSOR", m_recipient);

        getIPCMessenger()->sendMessage(e);

        return true;
    }

protected:
private:
    struct _modify_commands
    {
        // list of tag paths for deletion
        std::list<std::string> erase;
        // list of tag paths and values for modification
        std::list<std::pair<std::string, std::string>> modify;
        // list of tag paths and values for insertion
        std::list<std::pair<std::string, std::string>> insert;

        _modify_commands& operator+=(const _modify_commands& rhs)
        {
            erase.insert(erase.end(), rhs.erase.begin(), rhs.erase.end());
            modify.insert(modify.end(), rhs.modify.begin(), rhs.modify.end());
            insert.insert(insert.end(), rhs.insert.begin(), rhs.insert.end());

            return *this;
        }
    };

    int load_commands(XmlNode root, _modify_commands& cmds)
    {
        int num_commands = 0;
        XmlNode dcmodify = root.getChildByName("dcmodify");
        while (dcmodify)
        {
            XmlNode cmd = dcmodify.firstChild();
            while (cmd)
            {
                if (cmd.isName("modify"))
                {
                    cmds.modify.emplace_back(cmd.getAttribute("tag").c_str(), cmd.getString().c_str());
                    num_commands++;
                }
                else if (cmd.isName("insert"))
                {
                    cmds.insert.emplace_back(cmd.getAttribute("tag").c_str(), cmd.getString().c_str());
                    num_commands++;
                }
                else if (cmd.isName("erase"))
                {
                    cmds.erase.emplace_back(cmd.getAttribute("tag").c_str());
                    num_commands++;
                }
                cmd = cmd.nextSibling();
            }
            dcmodify = dcmodify.getNextSiblingByName();
        }
        return num_commands;
    }

    std::string m_update_params;
    std::string m_subject;
    std::string m_recipient;
};

class DataTaskExecutor : public somi::parallel::worker
{
public:
    DataTaskExecutor(uint64_t id, std::unique_ptr<SomiDataProcessorTask> task)
    : somi::parallel::worker(id)
    , m_task(std::move(task))
    {
    }

private:
    std::unique_ptr<SomiDataProcessorTask> m_task;

    void run() override final
    {
        if (m_task)
            m_task->execute();
    }
};

// SomiDataProcessor

SomiDataProcessor::SomiDataProcessor(unsigned int max_workers)
: somi::parallel::activemanager(max_workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_DATAPROCESSOR_LOG)
{
}

SomiDataProcessor::~SomiDataProcessor()
{
}

void SomiDataProcessor::workBegin()
{
    _somiLOG_DEBUG("Entering data processor main loop");
    somi::parallel::activemanager::workBegin();
}

std::unique_ptr<somi::worker> SomiDataProcessor::makeNextWorker(somi::worker::worker_id_t worker_id)
{
    uint64_t uptime = getUpTimeSeconds();

    for (auto it = m_tasks.begin(); it != m_tasks.end(); it++)
    {
        uint64_t task_time = it->second->getExecTime();

        if (task_time <= uptime)
        {
            _somiVLOG_INFO("Executing task '%s'", it->first.c_str());

            std::unique_ptr<DataTaskExecutor> w = std::make_unique<DataTaskExecutor>(worker_id, std::move(it->second));
            m_tasks.erase(it);
            return w;
        }
    }

    return nullptr;
}

void SomiDataProcessor::workDone()
{
    _somiVLOG_DEBUG("Exiting data processor main loop (%d)", static_cast<int>(cancelled()));
    somi::parallel::activemanager::workDone();
}

bool SomiDataProcessor::addTask(SomiDataProcessorTask* task)
{
    if (!task)
        return false;

    {
        auto locker = acquireManagerWriteLock();

        m_tasks.emplace(task->getTaskUID(), task);
    }

    wakeUpManager();

    return true;
}

void SomiDataProcessor::taskUpdateStudy(const std::string& params, const std::string& recipient, const std::string& subject)
{
    _somiLOG_DEBUG("Update study task");

    _deStudyUpdateDicom* task = new _deStudyUpdateDicom(params, recipient, subject);
    chainLog(task);

    addTask(task);
}

void SomiDataProcessor::taskRemoveFromWorklist(
    const std::string& storageName, const std::string& studyUID, const std::string& accnum)
{
    _somiVLOG_DEBUG("Add remove worklist task %s, %s, %s", storageName.c_str(), studyUID.c_str(), accnum.c_str());

    _deStudyRemoveWorklist* task = new _deStudyRemoveWorklist(storageName, studyUID, accnum);
    chainLog(task);

    addTask(task);
}

void SomiDataProcessor::taskRemoveFromStudylist(
    const std::string& requestor, const std::string& storageName, const std::string& studyUID)
{
    _somiVLOG_DEBUG("Add remove study task %s, %s", storageName.c_str(), studyUID.c_str());

    _deStudyRemoveStudylist* task = new _deStudyRemoveStudylist(requestor, storageName, studyUID);
    chainLog(task);

    addTask(task);
}

void SomiDataProcessor::taskCompleteStudy(
    const std::string& storageName, const std::string& studyUID, const std::string& accnum, int eventType)
{
    _somiVLOG_DEBUG("Add complete study task %s, %s, %s, %d", storageName.c_str(), studyUID.c_str(), accnum.c_str(), eventType);

    _deStudyCompleteTask* task = new _deStudyCompleteTask(storageName, studyUID, accnum, eventType);
    chainLog(task);

    addTask(task);
}
