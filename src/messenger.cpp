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
#include <somi/globals.h>
#include <somi/utils/utils.h>
#include <somi/utils/fsutils.h>
#include <somi/ipc.h>
#include <somi/ipcevent.h>
#include <somi/ipcclient.h>
#include <somi/dataobj.h>
#include <somi/messenger.h>
#include <somi/storages.h>
#include <somi/priors.h>
#include <somi/process.h>
#include <somi/utils/list.h>
#include <somi/utils/strutil.h>
#include <somi/utils/urlstring.h>
#include <somi/data/keyvalues.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <stdint.h>
#include <time.h>
#include <somi/enums.h>
#include <somi/global_logfactory.h>
#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/storagebase.h>
#include <filesystem>
#include <chrono>
#include <cmath>
#include <fstream>
#include <list>
#include <memory>
#include <mutex>
#include <semaphore>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

class SomiIPCMessageSender : public somi::parallel::worker, public somi::parallel::waiting, public SomiLogger
{
public:
    SomiIPCMessageSender(SomiIPCClient* client);

    ~SomiIPCMessageSender() override;

    void sendMessage(const SomiIPCEvent& e);

    void cancel() override
    {
        somi::parallel::worker::cancel();
        wakeup();
    }

protected:
    void processOutgoingMessages();

private:
    std::mutex m_mutex;
    std::list<SomiIPCEvent> m_events;
    SomiIPCClient* m_client;

    void run() override final;
};

class SomiIPCMessageReceiver : public somi::parallel::worker, public SomiLogger
{
public:
    SomiIPCMessageReceiver(SomiIPCClient* client, SomiIPCMessenger* messenger);

    ~SomiIPCMessageReceiver() override;

protected:
private:
    SomiIPCClient* m_client;
    SomiIPCMessenger* m_messenger;

    void run() override final;
};

SomiIPCMessenger::SomiIPCMessenger(void)
: somi::parallel::worker(0)
, somi::parallel::waiting(100)
, SomiLogger(getLogStorageFactory(), SOMI_DATAPROCESSOR_LOG)
, m_client(std::make_unique<SomiIPCClient>("DCMENGINE"))
{
    m_sender = std::make_unique<SomiIPCMessageSender>(m_client.get());
    chainLog(m_sender.get());
    m_receiver = std::make_unique<SomiIPCMessageReceiver>(m_client.get(), this);
    chainLog(m_receiver.get());
}

SomiIPCMessenger::~SomiIPCMessenger(void)
{
}

void SomiIPCMessenger::setTcpPort(int tcpPort)
{
    if (m_client != nullptr)
        m_client->use_tcp_socket(DEIPC_TIMEOUT_CONNECT, "", tcpPort);
}

#ifndef _MSC_VER
void SomiIPCMessenger::setUnixPath(std::string unixPath)
{
    if (m_client != nullptr)
        m_client->use_unix_socket(DEIPC_TIMEOUT_CONNECT, unixPath);
}
#endif

void SomiIPCMessenger::run()
{
    m_receiver->start();
    m_sender->start();

    while (!cancelled())
    {
        somi::parallel::waiting::wait();

        processIncomingMessages();
    }

    m_receiver->cancel();
    m_sender->cancel();

    m_receiver->join();
    m_sender->join();
}

void SomiIPCMessenger::processIncomingMessages()
{
    m_semMutex.lock();
    std::list<std::unique_ptr<SomiIPCEvent>> list{ std::move(m_messages) };  // NOLINT
    m_semMutex.unlock();

    for (const auto& e : list)
    {
        if (e->getName() == "HL7-RESULT-REPLY")
        {
            std::string msg_uid = e->getInReplyToUid();
            std::string req_event_key, req_event_data;

            if (somi::data::getKeyValues()->getValue(msg_uid, req_event_key).good()
                && somi::data::getKeyValues()->getValue(req_event_key, req_event_data).good())
            {
                somi::list req;

                req.Parse(req_event_data);

                time_t now = time(0);
                unsigned int timeout = static_cast<unsigned int>(std::max(0, req.Findi("timeout")));
                time_t expire = req.Findi64("created") + timeout;
                int64_t delay = expire - now;

                if (delay > 0)
                {
                    bool apply = false;

                    if (req.Findi("hasvalue"))
                    {
                        std::string_view sv = req.Find("value");

                        _somiVLOG_WARN(
                            "Received DUPLICATED data (prev = %.*s) from ext source (timeout=%u, %d sec remains), SKIPPING '%s:%s = %s'",
                            static_cast<int>(sv.length()),
                            sv.data(),
                            timeout,
                            static_cast<int>(delay),
                            msg_uid.c_str(),
                            req_event_key.c_str(),
                            e->getBody().c_str());

                        if (e->getOther("force") == "yes")
                        {
                            _somiLOG_WARN("Force apply filter");
                            apply = true;
                        }
                    }
                    else
                    {
                        std::string arrayDelim = e->getOther("array");

                        if (arrayDelim.length())
                        {
                            req.Add("arraydelim", arrayDelim);
                        }
                        req.Add("value", somi::url::Encode(e->getBody()));
                        req.Add("hasvalue", "1");

                        somi::data::getKeyValues()->setValue(req_event_key, timeout, req.ToString());
                        _somiVLOG_INFO("Received data from ext source (timeout=%u, %d sec remains), caching '%s:%s = %s'",
                            timeout,
                            static_cast<int>(delay),
                            msg_uid.c_str(),
                            req_event_key.c_str(),
                            e->getBody().c_str());
                        apply = true;
                    }

                    if (apply)
                    {
                        std::string storageName, studyUid;

                        storageName = req.Find("storage", "");
                        studyUid = req.Find("study", "");
                        if (storageName.length())
                        {
                            _somiVLOG_DEBUG("Locking storage %s", storageName.c_str());

                            std::shared_ptr<SomiStorage> storage = getStorageManager()->getStorageByName(storageName);

                            if (storage)
                            {
                                _somiVLOG_DEBUG("Locking study %s", studyUid.c_str());

                                SomiStorageStudy* study = storage->getStudy(studyUid, true);

                                if (study)
                                {
                                    SomiStorageItemLocker lock(study, true, true, true);

                                    study->applyDelayedFilter(msg_uid);
                                }
                                else
                                {
                                    _somiVLOG_ERR("Unable to write-lock study %s", studyUid.c_str());
                                }
                            }
                        }
                    }
                }
                else
                {
                    _somiVLOG_WARN(
                        "Received data from ext source (timeout=%d, expired %d sec ago) request, SKIPPING! '%s:%s = %s'",
                        req.Findi("timeout"),
                        static_cast<int>(std::abs(delay)),
                        msg_uid.c_str(),
                        req_event_key.c_str(),
                        e->getBody().c_str());
                }
            }
            else
            {
                _somiVLOG_WARN("Received data from ext source for non existent request, SKIPPING! '%s = %s'",
                    msg_uid.c_str(),
                    e->getBody().c_str());
            }

            //            if (cres)
            //            {
            //                cres->executeActor(checkIfStudyDataRequestsFinished(cres->getStorageName(), cres->getStudyUid()));
            //            }
        }
        else if (e->getName() == "DICOM-PULL-PRIORS")
        {
            auto localDevice = e->getOther("local_device");
            _somiVLOG_WARN("Request priors : local %s", localDevice.c_str());

            std::string msgFilePath;
            if (!e->getFilePath("message.dcm", msgFilePath))
            {
                _somiVLOG_ERR("Can't get path to event %s file: message.dcm", e->getUid().c_str());
            }
            else
            {
                DcmFileFormat dfile;
                OFCondition cond = dfile.loadFile(msgFilePath.c_str(), EXS_Unknown, EGL_noChange, 4096, ERM_autoDetect);
                if (cond.good())
                {
                    somi::data::object mo(&dfile);
                    mo.setNetworkParams().calledAddress(somi::net::Address(localDevice));
                    auto prior_rule_name = e->getOther("prior_name");
                    _somiVLOG_WARN("Run prior rule '%s'", prior_rule_name.c_str());
                    getPriorManager()->fetch(prior_rule_name, mo);
                }
                else
                {
                    _somiVLOG_ERR("Can't open dicom file '%s', %s", msgFilePath.c_str(), cond.text());
                }
            }
            e->remove();
        }
        else if (e->getName().find("DICOM-UPDATE-DATA") == 0)
        {
            _somiLOG_WARN("Request update dicom data");

            std::string msgFilePath;

            if (!e->getFilePath("message.xml", msgFilePath))
            {
                _somiVLOG_ERR("Can't get path to event %s file: message.xml", e->getUid().c_str());
            }
            else
            {
                std::string s;
                if (deFileToString(msgFilePath, s))
                {
                    getDataProcessor()->taskUpdateStudy(s, e->getSender(), e->getInReplyToUid());
                }
                else
                {
                    _somiVLOG_ERR("Failed to open %s", msgFilePath.c_str());
                }
            }
            e->remove();
        }
        else if (e->getName().find("DICOM-REMOVE-WORKLIST") == 0)
        {
            _somiLOG_WARN("Request to cancel Worklist order");

            std::string storage = e->getOther("storage");
            std::string studyUID = e->getOther("study");
            std::string studyAccNum = e->getOther("accnum");

            getDataProcessor()->taskRemoveFromWorklist(storage, studyUID, studyAccNum);

            e->remove();
        }
        else if (e->getName().find("DICOM-REMOVE-STUDY") == 0)
        {
            _somiLOG_WARN("Request to delete studylist entry");

            std::string storage = e->getOther("storage");
            std::string studyUID = e->getOther("study");

            getDataProcessor()->taskRemoveFromStudylist(e->getSender(), storage, studyUID);

            e->remove();
        }
        else if (e->getName().find("DICOM-SET-COMPLETE-STUDY") == 0)
        {
            std::string storage = e->getOther("storage");
            std::string studyUid = e->getOther("study");
            std::string accnum = e->getOther("accnum");

            _somiVLOG_WARN("Request to mark study %s:%s:%s as COMPLETE", storage.c_str(), studyUid.c_str(), accnum.c_str());

            getDataProcessor()->taskCompleteStudy(storage, studyUid, accnum, 0);

            e->remove();
        }
    }
}

void SomiIPCMessenger::sendMessage(const SomiIPCEvent& e)
{
    if (m_sender)
    {
        m_sender->sendMessage(e);
    }
}

void SomiIPCMessenger::addMessage(std::unique_ptr<SomiIPCEvent> e)
{
    std::unique_lock locker(m_semMutex);

    m_messages.emplace_back(std::move(e));
    wakeup();
}

void SomiIPCMessenger::notifyNewStudy(const somi::net::DicomSession& session,
    const std::string& studyUid,
    const std::string& storage,
    const somi::data::object* mo)
{
    SomiIPCEvent e("INCOMING-DICOM-STUDY", createGUID(), "", "", "", "HL7ENGINE", 0);

    e.addOther("study", studyUid);
    e.addOther("storage", storage);
    e.addOther("caller", session.callingAddress().toString());
    e.addOther("callee", session.calledAddress().toString());

#if 0
    std::string xmlFile = somi::fsutil::getTempFileName(getWorkPath());

    if (mo && mo->writeXML(xmlFile.c_str()))
    {
        e.addFile(xmlFile, "dataset.xml", true, true, true);
    }
#endif

    if (mo)
    {
        std::string dcmFile = somi::fsutil::getTempFileName(getWorkPath());
        OFCondition mo_cond = mo->writeDicom(dcmFile, true);
        if (mo_cond.good())
        {
            e.addFile(dcmFile, "dataset.dcm", true, true, true);
            _somiVLOG_DEBUG("Embed dicom dataset file (%s) to event %s", dcmFile.c_str(), e.getName().c_str());
        }
        else
        {
            _somiVLOG_ERR(
                "Failed to create dicom dataset (%s) for event %s: %s", dcmFile.c_str(), e.getName().c_str(), mo_cond.text());
        }
    }
    sendMessage(e);
}

void SomiIPCMessenger::notifyNewSR(const somi::net::DicomSession& session,
    const std::string& studyUid,
    [[maybe_unused]] const std::string& instanceUid,
    const std::string& storage,
    const somi::data::object* mo)
{
    SomiIPCEvent e("INCOMING-DICOM-SR", createGUID(), "", "", "", "HL7ENGINE", 0);

    e.addOther("study", studyUid);
    e.addOther("instance", studyUid);
    e.addOther("storage", storage);
    e.addOther("caller", session.callingAddress().toString());
    e.addOther("callee", session.calledAddress().toString());

    std::string dcmFile = somi::fsutil::getTempFileName(getWorkPath());
    if (mo && mo->writeDicom(dcmFile, true).good())
    {
        e.addFile(dcmFile, "dataset.dcm", true, true, true);
    }

    sendMessage(e);
}

void SomiIPCMessenger::notifyDuplicateStudy(const somi::net::DicomSession& session,
    const std::string& studyUid,
    const std::string& storage,
    const somi::data::object* mo)
{
    SomiIPCEvent e("INCOMING-DICOM-DUPSTUDY", createGUID(), "", "", "", "HL7ENGINE", 0);

    e.addOther("study", studyUid);
    e.addOther("storage", storage);
    e.addOther("caller", session.callingAddress().toString());
    e.addOther("callee", session.calledAddress().toString());

#if 0
    std::string xmlFile = somi::fsutil::getTempFileName(getWorkPath());

    if (mo && mo->writeXML(xmlFile.c_str()))
    {
        e.addFile(xmlFile, "dataset.xml", true, true, true);
    }
#endif

    std::string dcmFile = somi::fsutil::getTempFileName(getWorkPath());
    if (mo && mo->writeDicom(dcmFile, true).good())
    {
        e.addFile(dcmFile, "dataset.dcm", true, true, true);
    }

    sendMessage(e);
}

void SomiIPCMessenger::notifySwitchRouteChannel(const std::string& routeUid,
    int channel,
    const std::string& prev_ae,
    const std::string& prev_host,
    int prev_port,
    const std::string& new_ae,
    const std::string& new_host,
    int new_port)
{
    SomiIPCEvent e("DICOM-ROUTE-SWITCH-CHANNEL", createGUID(), "", "", "", "AUDIT-*", 0);

    e.addOther("route_uid", routeUid);
    e.addOther("channel", i2ostr(channel));
    e.addOther("prev_ae", prev_ae);
    e.addOther("prev_host", prev_host);
    e.addOther("prev_port", i2ostr(prev_port));
    e.addOther("new_ae", new_ae);
    e.addOther("new_host", new_host);
    e.addOther("new_port", i2ostr(new_port));

    sendMessage(e);
}

void SomiIPCMessenger::notifyDestinationStatus(bool isDown, const std::string& routeUid, somi::net::Address address)
{
    if (isDown)
    {
        SomiIPCEvent e("DICOM-DESTINATION-DOWN", createGUID(), "", "", "", "AUDIT-*", 0);

        e.addOther("uid", routeUid);
        e.addOther("ae", address.path().toString());
        e.addOther("host", address.host().tcp_hostname());
        e.addOther("port", address.port().toString());

        sendMessage(e);
    }
    else
    {
        SomiIPCEvent e("DICOM-DESTINATION-UP", createGUID(), "", "", "", "AUDIT-*", 0);

        e.addOther("uid", routeUid);
        e.addOther("ae", address.path().toString());
        e.addOther("host", address.host().tcp_hostname());
        e.addOther("port", address.port().toString());

        sendMessage(e);
    }
}

void SomiIPCMessenger::notifyCompleteStudy(const somi::net::DicomSession& session,
    const std::string& studyUid,
    const std::string& storage,
    unsigned long num_images,
    const somi::data::object* mo)
{
    SomiIPCEvent e("COMPLETE-DICOM-STUDY", createGUID(), "", "", "", "HL7ENGINE", 0);

    e.addOther("study", studyUid);
    e.addOther("storage", storage);
    e.addOther("caller", session.callingAddress().toString());
    e.addOther("callee", session.calledAddress().toString());
    e.addOther("num_images", std::to_string(num_images));

#if 0
    std::string xmlFile = somi::fsutil::getTempFileName(getWorkPath());

    if (mo && mo->writeXML(xmlFile.c_str()))
    {
        e.addFile(xmlFile, "dataset.xml", true, true, true);
    }
#endif

    std::string dcmFile = somi::fsutil::getTempFileName(getWorkPath());
    if (mo && mo->writeDicom(dcmFile, true).good())
    {
        e.addFile(dcmFile, "dataset.dcm", true, true, true);
    }

    sendMessage(e);

    SomiIPCEvent e1("COMPLETE-DICOM-STUDY", createGUID(), "", "", "", "AUDIT-*", 0);

    e1.addOther("study", studyUid);
    e1.addOther("storage", storage);
    e1.addOther("caller", session.callingAddress().toString());
    e1.addOther("callee", session.calledAddress().toString());
    e1.addOther("num_images", std::to_string(num_images));

    sendMessage(e1);
}

void SomiIPCMessenger::notifyStudySent(
    const std::string& studyUid, const std::string& storage, const std::string& remoteUid, const std::string& logUid)
{
    SomiIPCEvent e("SENT-DICOM-STUDY", createGUID(), "", "", "", "AUDIT-*", 0);

    e.addOther("study", studyUid);
    e.addOther("storage", storage);
    e.addOther("remote_uid", remoteUid);
    e.addOther("log_uid", logUid);

    sendMessage(e);
}

void SomiIPCMessenger::notifyStudyRouted(
    const std::string& studyUid, const std::string& storage, const std::string& routeUid, unsigned int transfer_status)
{
    SomiIPCEvent e("ROUTED-DICOM-STUDY", createGUID(), "", "", "", "AUDIT-*", 0);

    e.addOther("study", studyUid);
    e.addOther("storage", storage);
    e.addOther("route_uid", routeUid);
    e.addOther("route_status", routeStatus_to_str(transfer_status));

    sendMessage(e);
}

void SomiIPCMessenger::notifyNewHL7(
    const somi::net::HL7Session& session, const std::string& storage, const std::string& mcid, const std::string& hl7_message)
{
    std::string ocid = std::to_string(session.cid());

    SomiIPCEvent e("INCOMING-HL7-MESSAGE",
        createGUID(),
        "",
        "storage=" + storage + "\nremote_addr=" + session.callingAddress().host().toString()
            + "\nport=" + session.calledAddress().port().toString() + "\nhl7file=" + mcid + "\ncid=" + ocid + "\n",
        "",
        "HL7ENGINE",
        0);

    e.addOther("storage", storage);
    e.addOther("caller", session.callingAddress().toString());
    e.addOther("callee", session.calledAddress().toString());
    e.addOther("hl7_message_id", mcid);
    e.addOther("cid", ocid);

    const std::string hl7_file_name = somi::fsutil::getTempFileName(getWorkPath());
    const std::string hl7_file_path = getWorkPath() + std::filesystem::path::preferred_separator + hl7_file_name;
    std::ofstream hl7File(hl7_file_path.c_str(), std::ios::out | std::ios::binary);
    if (!hl7File.is_open())
    {
        _somiVLOG_ERR("Failed to open file for writing HL7 message: %s", hl7_file_path.c_str());
        return;
    }
    hl7File << hl7_message;
    hl7File.close();

    e.addFile(hl7_file_path, hl7_file_name, true, true);

    sendMessage(e);
}

void SomiIPCMessenger::notifyNewORU(const somi::net::HL7Session& session,
    const std::string& storage,
    const std::string& mcid,
    [[maybe_unused]] const std::string& hl7_file_name)
{
    std::string ocid = std::to_string(session.cid());

    SomiIPCEvent e("INCOMING-HL7-MESSAGE-ORU", createGUID(), "", "", "", "AUDIT-*", 0);

    e.addOther("storage", storage);
    e.addOther("caller", session.callingAddress().toString());
    e.addOther("callee", session.calledAddress().toString());
    e.addOther("hl7_message_id", mcid);
    e.addOther("cid", ocid);
    //    e.addFile(hl7_file_name, "message.hl7", true, false);

    sendMessage(e);
}

void SomiIPCMessenger::notifyCustomEvent(const somi::net::DicomSession& session,
    const std::string& recipient,
    const std::string& eventName,
    const std::string& studyUid,
    const std::string& storage,
    const somi::data::object* mo)
{
    SomiIPCEvent e(eventName, createGUID(), "", "", "", recipient, 0);

    e.addOther("study", studyUid);
    e.addOther("storage", storage);
    e.addOther("caller", session.callingAddress().toString());
    e.addOther("callee", session.calledAddress().toString());

#if 0
    std::string xmlFile = somi::fsutil::getTempFileName(getWorkPath());

    if (mo && mo->writeXML(xmlFile.c_str()))
    {
        e.addFile(xmlFile, "dataset.xml", true, true, true);
    }
#endif

    std::string dcmFile = somi::fsutil::getTempFileName(getWorkPath());
    if (mo && mo->writeDicom(dcmFile, true).good())
    {
        e.addFile(dcmFile, "dataset.dcm", true, true, true);
    }

    sendMessage(e);
}

void SomiIPCMessenger::notifyCustomEvent(const std::string& event_name,
    const std::string& event_uid,
    const std::string& inreplyto_uid,
    const std::string& event_body,
    const std::string& sender,
    const std::string& recipient,
    unsigned int event_timeout,
    std::string event_flags,
    std::unordered_map<std::string, std::string> data,
    const std::string& mo_name,
    const somi::data::object* mo)
{
    SomiIPCEvent e(event_name, event_uid, inreplyto_uid, event_body, sender, recipient, event_timeout, event_flags);

    for (const auto& p : data)
    {
        e.addOther(p.first, p.second);
    }

    if (mo)
    {
        auto filename = somi::fsutil::getTempFileName(getWorkPath());
        if (mo->writeDicomWithCurrentTransferSyntax(filename).good())
        {
            e.addFile(filename, mo_name, true, true, true);

            // we have file in event, so store event
            e.store(somi::fsutil::addElementToFilePath(getEventsPath(), e.getUid()));
        }
    }

    sendMessage(e);
}

SomiIPCMessenger::ipcRequestResultStatus SomiIPCMessenger::requestStringFromHL7Source(const std::string& storageName,
    const std::string& studyUid,
    const std::string& reqname,
    int idx,
    unsigned int timeout,
    std::string& result,
    const somi::data::object* mo,
    std::string* refuid,
    unsigned int* delay_time)
{
    _somiVLOG_DEBUG("Client requests for external HL7 data for [%s, %s] reqname=%s index %d timeout %u",
        storageName.c_str(),
        studyUid.c_str(),
        reqname.c_str(),
        idx,
        timeout);

    somi::list req;
    std::string req_event_data;
    std::string req_event_key = storageName + "_" + studyUid + "_" + reqname;

    m_semMutex.lock();

    if (somi::data::getKeyValues()->getValue(req_event_key, req_event_data).good())
    {
        m_semMutex.unlock();

        req.Parse(req_event_data);

        if (req.Findi("hasvalue"))
        {
            std::string value = somi::url::Decode(req.Find("value", ""));

            std::string_view arrayDelim = req.Find("arraydelim");

            if (arrayDelim.length())
            {
                result = "";
                somi::strutil::Tokenizer tkz(value, arrayDelim);
                while (tkz.nextToken())
                {
                    std::string token(tkz.getToken());
                    if (idx == 0)
                    {
                        result = token;
                        break;
                    }
                    idx--;
                }
            }
            else
            {
                if (idx == 0)
                {
                    result = value;
                }
                else
                {
                    result = "";
                }
            }

            _somiVLOG_DEBUG(
                "Taking result '%s' from pre-cached IPC request record '%s'", result.c_str(), req_event_key.c_str());
            return irs_avail;
        }

        time_t now = time(0);
        time_t expire = req.Findi64("created") + req.Findi("timeout");
        int64_t delay = expire - now;

        if (delay <= 0)
        {
            _somiVLOG_DEBUG("IPC Request record '%s' is expired, skipping it...", req_event_key.c_str());
            return irs_notavail;
        }

        _somiVLOG_DEBUG("IPC Request '%s' was precached but we are still waiting (%d sec remain) for result...",
            req_event_key.c_str(),
            static_cast<int>(delay));

        if (delay_time)
            *delay_time = static_cast<unsigned int>(delay);

        if (refuid)
            *refuid = req.Find("refuid", "");

        return irs_waiting;
    }

    SomiIPCEvent e(reqname, createGUID(), "", "", "", "HL7ENGINE", timeout);

    req.Add("storage", storageName);
    req.Add("study", studyUid);
    req.Add64("created", time(0));
    req.Add("timeout", static_cast<int>(timeout));
    req.Add("refuid", e.getUid());
    req.Add("reqname", reqname);

    somi::data::getKeyValues()->setValue(req_event_key, timeout, req.ToString());
    somi::data::getKeyValues()->setValue(e.getUid(), timeout, req_event_key);

    m_semMutex.unlock();

#if 0
    std::string xmlFile = somi::fsutil::getTempFileName(getWorkPath());

    if (mo)
    {
        if (mo->writeXML(xmlFile.c_str()))
        {
            e.addFile(xmlFile, "dataset.xml", true, true, true);
        }
        else
        {
            _somiVLOG_ERR("Failed to create dataset file %s", xmlFile.c_str());
        }
    }
#endif

    std::string dcmFile = somi::fsutil::getTempFileName(getWorkPath());
    if (mo)
    {
        if (mo->writeDicom(dcmFile, true).good())
        {
            e.addFile(dcmFile, "dataset.dcm", true, true, true);
        }

        e.addOther("caller", mo->getNetworkParams().callingAddress().toString());
        e.addOther("callee", mo->getNetworkParams().calledAddress().toString());
    }

    sendMessage(e);

    if (delay_time)
        *delay_time = timeout;

    if (refuid)
        *refuid = e.getUid();

    _somiVLOG_DEBUG("IPC Request '%s' was sent, expire time is (%u sec)", req_event_key.c_str(), timeout);

    return irs_waiting;
}

SomiIPCMessageSender::SomiIPCMessageSender(SomiIPCClient* client)
: somi::parallel::worker(0)
, somi::parallel::waiting(333)
, m_client(client)
{
}

SomiIPCMessageSender::~SomiIPCMessageSender()
{
}

void SomiIPCMessageSender::run()
{
    while (!cancelled())
    {
        somi::parallel::waiting::wait();

        processOutgoingMessages();
    }
}

void SomiIPCMessageSender::processOutgoingMessages()
{
    std::unique_lock locker(m_mutex);

    auto vfirst = m_events.begin();
    auto vend = m_events.end();
    while (vfirst != vend)
    {
        SomiIPCEvent* e = &(*vfirst);

        if (!e->getSender().length())
            e->setSender("DCMENGINE");

        e->store(getEventsPath() + e->getUid());

        if (m_client->new_event(DEIPC_TIMEOUT_MSG, (*vfirst), false))
        {
            auto vthis = vfirst++;
            m_events.erase(vthis);
            continue;
        }
        ++vfirst;
    }
}

void SomiIPCMessageSender::sendMessage(const SomiIPCEvent& e)
{
    std::unique_lock locker(m_mutex);

    m_events.push_back(e);
    wakeup();
}

SomiIPCMessageReceiver::SomiIPCMessageReceiver(SomiIPCClient* client, SomiIPCMessenger* messenger)
: somi::parallel::worker(0)
, m_client(client)
, m_messenger(messenger)
{
}

SomiIPCMessageReceiver::~SomiIPCMessageReceiver()
{
}

void SomiIPCMessageReceiver::run()
{
    while (!cancelled())
    {
        SomiIPCEvent* e = NULL;

        if (m_client->get_event(333, e))
        {
            if (e)
            {
                e->setEventPath(getEventsPath() + e->getUid());
                _somiVLOG_INFO("Received new event: %s", e->getInfo().c_str());

                m_messenger->addMessage(std::unique_ptr<SomiIPCEvent>(e));
            }
        }
        else
        {
            _somiVLOG_WARN("Unable connect to IPC server [%s]", m_client->status_msg().c_str());
            deSleep(1000);
        }
    }
}
