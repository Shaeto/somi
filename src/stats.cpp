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
#include <string_view>

SomiStatKeyManager::SomiStatKeyManager() : SomiLogger(getLogStorageFactory(), SOMI_GLOBAL_LOG)
{
}

SomiStatKeyManager::~SomiStatKeyManager()
{
}

bool SomiStatKeyManager::open()
{
    return true;
}

unsigned int SomiStatKeyManager::getCount() const
{
    return getPropertiesManager()->persistence().get_statKeyTable().size();
}

bool SomiStatKeyManager::analyze(std::string_view trigger_id, const somi::data::object& mo) const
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
