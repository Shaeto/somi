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
#include <somi/aes.h>
#include <somi/localaes.h>
#include <somi/remoteaes.h>
#include <somi/proxies.h>
#include <somi/scripting/library.h>
#include <somi/conditions/interpreter.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <time.h>
#include <somi/conditions/context.h>
#include <somi/data/container.h>
#include <somi/dataobj.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/properties.h>
#include <somi/properties/index.h>
#include <somi/properties/proxyentry.h>
#include <somi/properties/proxytable.h>
#include <functional>
#include <string>

SomiProxyManager::SomiProxyManager(somi::props::ProxyTable& table)
: TableManager<somi::props::ProxyTable>(table)
, SomiLogger(getLogStorageFactory(), SOMI_PROXY_LOG)
{
}

SomiProxyManager::~SomiProxyManager()
{
}

bool SomiProxyManager::open()
{
    return true;
}

bool SomiProxyManager::getEntry(
    const index_type& index, std::function<void(const index_type& index, const entry_type& entry)> reader) const
{
    return m_table
        .get(index,
            [&reader](const auto& idx, const auto& entry)
            {
                if (reader)
                    reader(idx, entry);
            })
        .good();
}

bool SomiProxyManager::isProxyRequest(const std::string& SOPClass,
    const somi::net::DicomSession& session,
    const somi::data::object& req,
    index_type& rule_index) const
{
    bool is_proxy = false;

    m_table.getEach(
        [&](index_type index, const entry_type& entry) -> bool
        {
            bool rule_result = false;
            int64_t rule_delay = 0;

            if (entry.enabled && matches(entry, SOPClass, session, req, rule_result, rule_delay) && rule_result)
            {
                if (rule_delay == 0)
                {
                    is_proxy = true;
                    rule_index = index;
                    return false;
                }
            }
            return true;
        });

    return is_proxy;
}

bool SomiProxyManager::matches(const entry_type& entry,
    const std::string& SOPClass,
    const somi::net::DicomSession& session,
    const somi::data::object& mo,
    bool& ruleResult,
    int64_t& ruleDelayInSeconds) const
{
    ruleResult = false;

    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(mo.getNetworkParams().cid()));

    somi::net::Addresses _proxySrcAddresses(getAES()->getRemoteAEManager()->resolve(entry.srcAddress));
    if (!_proxySrcAddresses.matches_any(session.callingAddress()))
    {
        _somiVLLOG_DEBUG(cid_log,
            "src address matching: %s!=%s",
            session.callingAddress().toString().c_str(),
            _proxySrcAddresses.toString().c_str());
        return false;
    }

    somi::net::Addresses _proxyLocalAddresses(getAES()->getLocalAEManager()->resolve(entry.localAddress));
    if (!_proxyLocalAddresses.matches_any(session.calledAddress()))
    {
        _somiVLLOG_DEBUG(cid_log,
            "local address matching: %s!=%s",
            session.calledAddress().toString().c_str(),
            _proxyLocalAddresses.toString().c_str());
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
            _somiVLLOG_ERR(cid_log,
                "Failed to execute condition: %s, %s. Proxying failed!",
                ((std::string) entry.condition).c_str(),
                rc.text());
            return false;
        }

        if (timeUntilTruth < 0)
        {
            ruleResult = false;
        }
        else if (timeUntilTruth == 0)
        {
            ruleResult = true;
            ruleDelayInSeconds = 0;
        }
        else
        {
            ruleResult = true;
            ruleDelayInSeconds = timeUntilTruth;
        }

        if (!ruleResult)
            return false;
    }
    else
    {
        ruleResult = true;
    }

    switch (entry.type)
    {
        case somi::props::ProxyEntry::Type::kPtWorklist:
            return (SOPClass == UID_FINDModalityWorklistInformationModel
                || SOPClass == UID_RETIRED_FINDGeneralPurposeWorklistInformationModel);
        case somi::props::ProxyEntry::Type::kPtQuery:
            return (SOPClass == UID_FINDPatientRootQueryRetrieveInformationModel
                || SOPClass == UID_FINDStudyRootQueryRetrieveInformationModel
#ifndef NO_PATIENTSTUDYONLY_SUPPORT
                || SOPClass == UID_RETIRED_FINDPatientStudyOnlyQueryRetrieveInformationModel
#endif
            );
        case somi::props::ProxyEntry::Type::kPtRetrieve:
            return (SOPClass == UID_MOVEPatientRootQueryRetrieveInformationModel
                || SOPClass == UID_GETPatientRootQueryRetrieveInformationModel
                || SOPClass == UID_MOVEStudyRootQueryRetrieveInformationModel
                || SOPClass == UID_GETStudyRootQueryRetrieveInformationModel
#ifndef NO_PATIENTSTUDYONLY_SUPPORT
                || SOPClass == UID_RETIRED_MOVEPatientStudyOnlyQueryRetrieveInformationModel
                || SOPClass == UID_RETIRED_GETPatientStudyOnlyQueryRetrieveInformationModel
#endif
            );
        case somi::props::ProxyEntry::Type::kPtCommitment:
            return (SOPClass == UID_StorageCommitmentPushModelSOPClass);
    }

    return false;
}

std::string SomiProxyManager::entryName(const index_type& index, const entry_type& entry)
{
    return (std::string) "[" + somi::net::to_string(entry.targetAddress) + "]." + std::to_string(index);
}
