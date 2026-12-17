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

#include <somi/stats.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/statkeytable.h>
#include <somi/net/address.h>
#include <somi/metrics/system.h>
#include <string_view>

SomiStatKeyManager::SomiStatKeyManager(unsigned int max_workers)
: somi::parallel::activemanager(max_workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_GLOBAL_LOG)
, update_system_last_time_{}
, update_system_freq_{ std::chrono::milliseconds{ 5000 } }
{
}

SomiStatKeyManager::~SomiStatKeyManager()
{
}

bool SomiStatKeyManager::open()
{
    m_system = std::make_unique<somi::metrics::System>();

    return true;
}

void SomiStatKeyManager::manage()
{
    if (m_system && getUpdateSystem())
    {
        auto [vmem, rss] = m_system->get_memory_usage();
        double global_cpu = m_system->get_cpu_load();
        double process_cpu = m_system->get_process_cpu_load();

        getPropertiesManager()->persistence().get_cpuLoad().update(global_cpu);
        getPropertiesManager()->persistence().get_cpuProcessLoad().update(process_cpu);
        getPropertiesManager()->persistence().get_memoryProcessUsage().update(rss);
    }

    // вызываем этап обработки завершённых задач и генерации новых
    somi::parallel::activemanager::manage();
}

bool SomiStatKeyManager::getUpdateSystem()
{
    // вычисляем нужно ли обновлять метрики
    if (update_system_freq_ == std::chrono::milliseconds::zero())
        // интервал не задан, всегда обновляем
        return true;

    // интервал задан
    if (update_system_last_time_ == std::chrono::steady_clock::time_point{})
    {
        // последнее время посылки неизвестно, обновляем
        update_system_last_time_ = std::chrono::steady_clock::now();
        return true;
    }

    auto currentTime = std::chrono::steady_clock::now();
    auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - update_system_last_time_);

    if (delta < update_system_freq_)
    {
        // время не пришло
        return false;
    }

    update_system_last_time_ = currentTime;

    return true;
}

std::unique_ptr<somi::worker> SomiStatKeyManager::makeNextWorker(somi::worker::worker_id_t)
{
    return nullptr;
}

size_t SomiStatKeyManager::getCount() const
{
    return getPropertiesManager()->persistence().get_statKeyTable().size();
}

bool SomiStatKeyManager::analyze(
    [[maybe_unused]] std::string_view trigger_id, [[maybe_unused]] const somi::data::object& mo) const
{
    // somi::props::StatKeyEntry::StkTrigger event
    // somi::props::StatKeyEntry::StkTrigger::kUrnSomiEventStorageDicomObjectNew
    // somi::props::StatKeyEntry::StkTrigger::kUrnSomiEventStorageDicomObjectDup
    // somi::props::StatKeyEntry::StkTrigger::kUrnSomiEventStorageDicomStudyDup
    // somi::props::StatKeyEntry::StkTrigger::kUrnSomiEventStorageDicomStudyNew
    // somi::props::StatKeyEntry::StkTrigger::kUrnSomiEventRouterDicomStudySent

#if 0
    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(mo.getNetworkParams().cid()));

    if (get_stkEnabled()!=_true)
    {
        _somiVLLOG_DEBUG(cid_log, "statistic %s is disabled", getRecordName().c_str());
        return false;
    }
    if (get_stkTrigger()!=event)
    {
        _somiVLLOG_DEBUG(cid_log, "event matching: %d!=%d", event, get_stkTrigger());
        return false;
    }

    somi::net::Addresses _stkSrcAddresses(remote_resolver.resolve(get_stkSrcAddress()));
    if (!_stkSrcAddresses.matches_any(mo.getNetworkParams().callingAddress()))
    {
            _somiVLLOG_DEBUG(cid_log, "src address matching: '%s'!='%s'", mo.getNetworkParams().callingAddress().toString().c_str(), _stkSrcAddresses.toString().c_str());
        return false;
    }

    somi::net::Addresses _stkLocalAddresses(local_resolver.resolve(get_stkLocalAddress()));
    if (!_stkLocalAddresses.matches_any(mo.getNetworkParams().calledAddress()))
    {
            _somiVLLOG_DEBUG(cid_log, "local address matching: '%s'!='%s'", mo.getNetworkParams().calledAddress().toString().c_str(), _stkLocalAddresses.toString().c_str());
        return false;
    }

    somi::net::Addresses _stkDstAddresses(remote_resolver.resolve(get_stkDstAddress()));
    if (!_stkDstAddresses.matches_any(mo.getNetworkParams().destAddress()))
    {
            _somiVLLOG_DEBUG(cid_log, "dst address matching: '%s'!='%s'", mo.getNetworkParams().destAddress().toString().c_str(), _stkDstAddresses.toString().c_str());
        return false;
    }
    if (get_stkCondition().length())
    {
        if (!m_condition_interpreter.get())
        {
            _somiVLLOG_ERR(cid_log, "Condition expression is invalid [%s]", get_stkCondition().c_str());
            return false;
        }

        int64_t timeUntilTruth;
        time_t event_time = time(0), event_horizon = event_time + 31 * 24 * 60 * 60;

        OFCondition rc = m_condition_interpreter->solve(timeUntilTruth, event_time, event_horizon, &mo, NULL);

        if (rc.bad())
        {
            _somiVLLOG_ERR(cid_log, "Failed to execute condition: %s, %s. Statistics failed!", get_stkCondition().c_str(), rc.text());
            return false;
        }

        if (timeUntilTruth != 0)
            return false;
    }

    // now we have to analyze object and update statistic record
    int64_t sl_value = 0;
    deStatLet *sl = reinterpret_cast<deStatLet *> (m_statlets)->GetOldest();
    std::string sl_hash;

    while (sl)
    {
        sl_hash += sl->analyze(mo);

        sl = reinterpret_cast<deStatLet *> (sl)->GetNewerItem();
    }

    if (sl_hash.length())
    {
        std::map<std::string , __deStatResult>::iterator it = m_statistics.find(sl_hash);
        if (it != m_statistics.end())
        {
            sl_value = (*it).second.value;
        }

        sl_value += get_stkValueDelta();

        m_statistics[sl_hash].value = sl_value;
        m_statistics[sl_hash].updated = time(0);
    }
    else
    {
    }
#endif

    return true;
}
