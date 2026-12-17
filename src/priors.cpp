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
#include <somi/data/sequence.h>
#include <somi/data/keyvalues.h>
#include <somi/utils/utils.h>
#include <somi/aes.h>
#include <somi/localaes.h>
#include <somi/remoteaes.h>
#include <somi/messenger.h>
#include <somi/scripting/context.h>
#include <somi/scripting/library.h>
#include <somi/machine/library.h>
#include <somi/priors.h>
#include <somi/priorman.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <time.h>
#include <somi/action/context.h>
#include <somi/action/interpreter.h>
#include <somi/conditions/context.h>
#include <somi/conditions/interpreter.h>
#include <somi/data/container.h>
#include <somi/dataobj.h>
#include <somi/dsi.h>
#include <somi/global_logfactory.h>
#include <somi/global_path.h>
#include <somi/logfactory.h>
#include <somi/machine.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/properties.h>
#include <somi/properties/index.h>
#include <somi/properties/priorentry.h>
#include <somi/properties/priortable.h>
#include <somi/scripting/factory.h>
#include <somi/scripting/interpreter.h>
#include <somi/utils/schedule.h>
#include <somi/worker.h>
#include <fstream>
#include <functional>
#include <iterator>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

/*
  Менеджер составления заявок на получение предыдущих DICOM исследований согласно правилам таблицы priorTable
*/

SomiPriorManager::SomiPriorManager(unsigned int max_workers, somi::props::PriorTable& table)
: TableManager<somi::props::PriorTable>(table)
, somi::parallel::activemanager(max_workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_DICOMPRIORS_LOG)
{
    m_requested_studies_last_check = 0;
    m_nextScheduledPullerCheck = 0;
}

SomiPriorManager::~SomiPriorManager()
{
}

bool SomiPriorManager::hasScheduled(const entry_type& entry,
    unsigned int minute,
    unsigned int hour,
    unsigned int day,
    unsigned int month,
    unsigned int dayofweek) const
{
    if (entry.enabled && entry.trigger == somi::props::PriorEntry::Trigger::kUrnSomiSchedule)
    {
        if (entry.schedule.check(minute, hour, day, month, dayofweek))
        {
            return true;
        }
    }
    return false;
}

bool SomiPriorManager::hasScheduled(const entry_type& entry, time_t schedule_time) const
{
    if (entry.enabled && entry.trigger == somi::props::PriorEntry::Trigger::kUrnSomiSchedule)
    {
        struct tm t;

#ifdef _MSC_VER
        localtime_s(&t, &schedule_time);
#else
        localtime_r(&schedule_time, &t);
#endif

        if (entry.schedule.check(static_cast<unsigned int>(t.tm_min),
                static_cast<unsigned int>(t.tm_hour),
                static_cast<unsigned int>(t.tm_mday),
                static_cast<unsigned int>(t.tm_mon + 1),
                static_cast<unsigned int>(t.tm_wday)))
        {
            return true;
        }
    }
    return false;
}

std::string SomiScheduledPriorPullerParameters::getSourceScript() const
{
    if (m_entry.sourceScript.length())
    {
        std::string script_file_name = getDBPath() + "scripts/lib/" + m_entry.sourceScript;
        std::ifstream f(script_file_name);
        if (f.good())
        {
            return { std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>() };
        }
        else
        {
            _somiVLOG_ERR("Failed to open script file: %s", script_file_name.c_str());
            // fallback to field value = script body
            return m_entry.sourceScript;
        }
    }
    return {};
}

class SomiScheduledPriorPullerWorker : public somi::parallel::worker, public SomiLogger
{
public:
    SomiScheduledPriorPullerWorker(uint64_t worker_id, const SomiScheduledPriorPullerParameters& params)
    : somi::parallel::worker(worker_id)
    , m_params(params)
    {
    }

    const SomiScheduledPriorPullerParameters& getParameters() const
    {
        return m_params;
    }

private:
    void run() override final
    {
        std::string script = m_params.getSourceScript();

        if (script.length())
        {
            _somiVLOG_INFO("Running scheduled priors source script (%" SIZE_T_FMT "u)", script.length());

            std::unique_ptr<somi::lua::Interpreter> dscr = somi::lua::getFactory()->allocate(this);
            if (dscr)
            {
                dscr->setExecutionTimeout(30);

                OFCondition cond = dscr->loadString(script, "priors");
                if (cond.bad())
                {
                    _somiVLOG_ERR("Unable to load script! [%s]", cond.text());
                }
                else
                {
                    _somiLOG_WARN("Running script...");

                    somi::dsi::node data;
                    data.create();

                    std::unique_ptr<somi::data::object> moSrc = std::make_unique<somi::data::object>(&data);

                    moSrc->setNetworkParams().callingAE(m_params.getEntry().localAddress.path().toString());

                    moSrc->setNetworkParams().calledAE(m_params.getEntry().localAddress.path().toString());
                    moSrc->setNetworkParams().calledHost(m_params.getEntry().localAddress.host().tcp_hostname());
                    moSrc->setNetworkParams().calledPort(m_params.getEntry().localAddress.port().tcp_port());

                    somi::lua::Context state(nullptr,
                        somi::lua::getFactory(),
                        getLogStorageFactory(),
                        somi::data::getKeyValues(),
                        somi::data::getSequences(),
                        somi::machine::getMachine(),
                        getIPCMessenger(),
                        getAES()->getLocalAEManager(),
                        getAES()->getRemoteAEManager());

                    state.data().insert(std::move(moSrc), "dicom", 0);

                    cond = dscr->execute(state);
                    if (cond.bad())
                    {
                        _somiVLOG_ERR("Script failed: %s", cond.text());
                    }
                    else
                    {
                        std::vector<std::unique_ptr<somi::data::object>> source_datasets;
                        state.data().take(source_datasets, "dicoms");

                        _somiVLOG_WARN("Script returned %u records", static_cast<unsigned int>(source_datasets.size()));

                        for (auto& n : source_datasets)
                        {
                            if (n)
                            {
                                n->setNetworkParams().callingAE(m_params.getEntry().localAddress.path().toString());

                                n->setNetworkParams().calledAE(m_params.getEntry().localAddress.path().toString());
                                n->setNetworkParams().calledHost(m_params.getEntry().localAddress.host().tcp_hostname());
                                n->setNetworkParams().calledPort(m_params.getEntry().localAddress.port().tcp_port());

                                getPriorManager()->fetch(m_params.getIndex(), m_params.getEntry(), true, *n);
                            }
                        }
                    }
                }
            }
        }
    }

    SomiScheduledPriorPullerParameters m_params;
};

void SomiPriorManager::workBegin()
{
    m_nextScheduledPullerCheck = getUpTimeSeconds() + 60;
    somi::parallel::activemanager::workBegin();
}

void SomiPriorManager::workDone()
{
    _somiLOG_WARN("Stopping prior manager");
    somi::parallel::activemanager::workDone();
}

void SomiPriorManager::manage()
{
    uint64_t uptime = getUpTimeSeconds();

    if (uptime > m_nextScheduledPullerCheck)
    {
        time_t now = time(0);

        struct tm t;

#ifdef _MSC_VER
        localtime_s(&t, &now);
#else
        localtime_r(&now, &t);
#endif

        m_table.getEach(
            [this, t](auto entry_index, const auto& entry) -> bool
            {
                if (hasScheduled(entry,
                        static_cast<unsigned int>(t.tm_min),
                        static_cast<unsigned int>(t.tm_hour),
                        static_cast<unsigned int>(t.tm_mday),
                        static_cast<unsigned int>(t.tm_mon + 1),
                        static_cast<unsigned int>(t.tm_wday)))
                {
                    _somiVLOG_INFO("%s record scheduled for execution at (%02d:%02d, %02d-%02d-%d), add to execution queue",
                        entryName(entry_index, entry).c_str(),
                        t.tm_min,
                        t.tm_hour,
                        t.tm_mday,
                        t.tm_mon + 1,
                        t.tm_wday);

                    m_tasks.emplace_back(entry_index, entry);

                    chainLog(m_tasks.back());
                }
                return true;
            });

        m_nextScheduledPullerCheck = uptime + 60;
    }
    // вызываем этап обработки завершённых задач и генерации новых
    somi::parallel::activemanager::manage();
}

std::unique_ptr<somi::worker> SomiPriorManager::makeNextWorker(somi::worker::worker_id_t worker_id)
{
    if (m_tasks.empty())
        return nullptr;

    std::unique_ptr<SomiScheduledPriorPullerWorker> worker_
        = std::make_unique<SomiScheduledPriorPullerWorker>(worker_id, m_tasks.front());
    chainLog(*worker_);
    m_tasks.pop_front();
    return worker_;
}

bool SomiPriorManager::fetch(const index_type& index, const entry_type& entry, bool skipMatching, const somi::data::object& mo)
{
    DEFINE_LOCAL_LOG(exe_log);
    chainLog(LOCAL_LOG(exe_log));
    LOCAL_LOG(exe_log).addLogMetainfo("CID", std::to_string(mo.getNetworkParams().cid()));

    std::string studyUid = mo.getStudyInstanceUid();
    std::string storageName = mo.getStorageName();

    if (!entry.enabled)
    {
        _somiVLLOG_DEBUG(exe_log,
            "study %s:%s prior %s is disabled",
            storageName.c_str(),
            studyUid.c_str(),
            entryName(index, entry).c_str());
        return false;
    }

    if (!skipMatching)
    {
        auto _priorSrcAddresses(
            static_cast<somi::net::AddressResolver*>(getAES()->getRemoteAEManager())->resolve(entry.srcAddress));

        if (!_priorSrcAddresses.matches_any(mo.getNetworkParams().callingAddress()))
        {
            _somiVLLOG_DEBUG(exe_log,
                "study %s:%s src address matching: '%s'!='%s'",
                storageName.c_str(),
                studyUid.c_str(),
                mo.getNetworkParams().calledAddress().toString().c_str(),
                _priorSrcAddresses.toString().c_str());
            return false;
        }

        auto _priorLocalAddresses(getAES()->getLocalAEManager()->resolve(entry.localAddress));
        if (!_priorLocalAddresses.matches_any(mo.getNetworkParams().calledAddress()))
        {
            _somiVLLOG_DEBUG(exe_log,
                "study %s:%s local address matching: '%s'!='%s'",
                storageName.c_str(),
                studyUid.c_str(),
                mo.getNetworkParams().calledAddress().toString().c_str(),
                _priorLocalAddresses.toString().c_str());
            return false;
        }

        if (!entry.condition.empty())
        {
            int64_t timeUntilTruth;
            time_t event_time = time(0), event_horizon = event_time + 364 * 24 * 60 * 60;

            somi::data::AutomationContainer data;
            data.insert(&mo, "dicom", 0);

            somi::condition::Context context(&data, event_time, event_horizon, this, somi::lua::getFactory());
            OFCondition rc = entry.condition.solve(context, timeUntilTruth);
            if (rc.bad())
            {
                _somiVLLOG_ERR(
                    exe_log, "Failed to execute priors condition: %s, %s.", std::string(entry.condition).c_str(), rc.text());
                return false;
            }

            if (timeUntilTruth != 0)
                return false;
        }
    }

    std::unique_ptr<somi::data::object> request_dataset
        = std::make_unique<somi::data::object>(new DcmDataset(), nullptr, nullptr, true);
    request_dataset->setNetworkParams(mo);

    if (!entry.requestMapping.empty())
    {
        somi::data::AutomationContainer data;

        data.insert(std::move(request_dataset), "dicom", 0);

        somi::action::Context context(
            &data, this, somi::lua::getFactory(), somi::data::getKeyValues(), somi::data::getSequences(), getIPCMessenger());

        entry.requestMapping.execute(context);

        std::unique_ptr<somi::data::object> result_dataset;
        if (data.take(result_dataset, "dicom", 0).bad())
        {
            _somiVLLOG_ERR(exe_log,
                "Script did not provide request dataset for study %s:%s priors",
                storageName.c_str(),
                studyUid.c_str());
            return false;
        }
        // копируем данные получившиеся на выходе скриптов автоматизации
        request_dataset = std::move(result_dataset);
    }

    if (!request_dataset->getDset() || request_dataset->getDset()->card() == 0)
    {
        _somiVLLOG_ERR(exe_log, "Empty ppriors request dataset for study %s:%s priors", storageName.c_str(), studyUid.c_str());
        return false;
    }
    // now we have to look for priors and pull them to us

    somi::net::Address dstAddress;

    if (entry.fetchDstAddress.path().defined())
    {
        // override c-move destination ae
        dstAddress = entry.fetchDstAddress;
    }
    else
    {
        dstAddress = mo.getNetworkParams().calledAddress();
    }

    std::unique_ptr<somi::data::object> src_mo
        = std::make_unique<somi::data::object>(mo.getDSI(true), mo.getStorageName().c_str(), true);
    src_mo->setNetworkParams(mo);

    if (!getPriorRequestManager()->processRequest(mo.getNetworkParams().calledAddress(),
            dstAddress,
            entry.fetchLimit,
            entry.findLimit,
            entry.executeDelay,
            entry.fetchSrcAddress,
            entry.reqType,
            entry.filterScript,
            std::move(src_mo),
            std::move(request_dataset)))
    {
    }

    return true;
}

bool SomiPriorManager::fetch(const std::string& name, const somi::data::object& mo)
{
    uint64_t uptime = getUpTimeSeconds();

    {
        auto locker = acquireManagerWriteLock();
        // убираем устаревшие данные о предыдущих запросах исследований
        if (uptime >= m_requested_studies_last_check)
        {
            auto it = m_requested_studies.begin();

            while (it != m_requested_studies.end())
            {
                if ((uptime - (*it).second) > 60 * 60)
                {
                    it = m_requested_studies.erase(it);
                    continue;
                }
                it++;
            }

            m_requested_studies_last_check = uptime + 60;
        }

        // проверяем было ли уже недавно запрошено данное исследование
        auto it = m_requested_studies.find(mo.getStudyInstanceUid());

        if (it != m_requested_studies.end())
        {
            // study was requested as prior
            _somiVLOG_INFO("Study %s already was requested as prior, skipping...", mo.getStudyInstanceUid().c_str());
            return true;
        }
    }

    m_table.getEach(
        [this, &name, &mo](const auto& idx, const entry_type& e) -> bool
        {
            if (e.enabled && e.trigger == somi::props::PriorEntry::Trigger::kUrnSomiEventStorageDicomStudyNew
                && (!name.length() || e.name == name))
            {
                if (!fetch(idx, e, name.length() > 0, mo)) {}
            }
            return true;
        });

    return true;
}

void SomiPriorManager::addRequestedStudy(const std::string& study_uid)
{
    auto locker = acquireManagerWriteLock();
    m_requested_studies[study_uid] = getUpTimeSeconds();
}

bool SomiPriorManager::checkRequestedStudy(const std::string& study_uid) const
{
    auto locker = acquireManagerReadLock();
    auto it = m_requested_studies.find(study_uid);
    return it != m_requested_studies.end();
}

std::string SomiPriorManager::entryName(const index_type& index, const entry_type& entry)
{
    return std::string("[") + somi::net::to_string(entry.fetchSrcAddress) + "]." + std::to_string(index);
}
