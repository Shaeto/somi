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
#include <somi/routes.h>
#include <somi/scripting/library.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <somi/conditions/context.h>
#include <somi/data/container.h>
#include <somi/dataobj.h>
#include <somi/dsi.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/utils/utils.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/routeentry.h>
#include <somi/properties/routetable.h>
#include <dcmtk/ofstd/ofdatime.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <ctime>
#include <functional>
#include <string>
#include <string_view>

SomiRouteManager::SomiRouteManager() : SomiLogger(getLogStorageFactory(), SOMI_ROUTING_LOG), m_opened(false)
{
}

SomiRouteManager::~SomiRouteManager(void)
{
    close();
}

bool SomiRouteManager::open(void)
{
    if (m_opened)
        return true;

    using namespace somi::props;

    // следим за состоянием некоторых скаляров связанных с таблицей маршрутизации
    getPropertiesManager()->persistence().get_routeTable().addEventListener(TableEntity<RouteTable>::EventType::kAny,
        "somi::dicom::SomiRouteManager",
        [this](auto event,
            [[maybe_unused]] const auto& index,
            [[maybe_unused]] const auto& entry,
            [[maybe_unused]] const auto& change_mask,
            [[maybe_unused]] const auto& entry_meta)
        {
            // обновляем состояние статистических скаляров
            switch (event)
            {
                case somi::props::TableEntity<RouteTable>::EventType::kLoad:
                case somi::props::TableEntity<RouteTable>::EventType::kAdd:
                    getPropertiesManager()->persistence().get_routeNumber().update(
                        [](auto& scalar)
                        {
                            scalar.routeNumber++;
                            return true;
                        });
                    break;
                case TableEntity<RouteTable>::EventType::kRemove:
                    getPropertiesManager()->persistence().get_routeNumber().update(
                        [](auto& scalar)
                        {
                            if (scalar.routeNumber == 0)
                                return false;
                            scalar.routeNumber--;
                            return true;
                        });
                    break;
                default:
                    break;
            }
        });

    m_opened = true;

    return true;
}

void SomiRouteManager::close()
{
    if (!m_opened)
        return;

    using namespace somi::props;

    getPropertiesManager()->persistence().get_routeTable().removeEventListener(
        TableEntity<RouteTable>::EventType::kAny, "somi::dicom::SomiRouteManager");

    m_opened = false;
}

bool SomiRouteManager::getEntry(
    const std::string& uid, std::function<void(const index_type& index, const entry_type& entry)> reader) const
{
    bool found_entry = false;

    getPropertiesManager()->persistence().get_routeTable().getEach(
        [&reader, &uid, &found_entry](const auto& idx, const auto& entry) -> bool
        {
            if (entry.uid == uid)
            {
                found_entry = true;
                if (reader)
                    reader(idx, entry);
                return false;
            }
            return true;
        });

    return found_entry;
}

bool SomiRouteManager::getPossibleRoutePaths(bool duplicate_study,
    bool duplicate_image,
    const somi::data::object& mo,
    somi::dsi::node& paths,
    bool& hasNewPaths,
    bool& hasUpdatedPaths)
{
    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(mo.getNetworkParams().cid()));

    std::string study_uid = mo.getStudyInstanceUid();
    std::string series_uid = mo.getSeriesInstanceUid();
    std::string image_uid = mo.getInstanceUid();

    hasNewPaths = false;
    hasUpdatedPaths = false;

    getPropertiesManager()->persistence().get_routeTable().getEach(
        [this,
            &LOCAL_LOG(cid_log),
            &mo,
            study_uid,
            series_uid,
            image_uid,
            duplicate_study,
            duplicate_image,
            &paths,
            &hasNewPaths,
            &hasUpdatedPaths]([[maybe_unused]] const auto& entry_index, const auto& entry) -> bool
        {
            // try to find route in the provided study active (previous) route paths, NULL if not found
            somi::dsi::node* ritem = paths.findSubStr(entry.uid);
            std::string subj;

            std::string_view subjname{ "" };

            // calculate route subject name
            switch (entry.subject)
            {
                case somi::props::RouteEntry::Subject::kRsubjStudy:
                    subj = study_uid;
                    subjname = "study";
                    break;
                case somi::props::RouteEntry::Subject::kRsubjSeries:
                    subj = series_uid;
                    subjname = "series";
                    break;
                case somi::props::RouteEntry::Subject::kRsubjImage:
                    subj = image_uid;
                    subjname = "image";
                    break;
            }

            if (ritem)
            {
                // skip route if provided study already has it but subject types not matched
                if (!ritem->matches(false, "subject", subjname))
                {
                    _somiVLLOG_WARN(cid_log,
                        "Study [%s] route subject %.*s differ from path settings, skipping path...",
                        study_uid.c_str(),
                        static_cast<int>(subjname.length()),
                        subjname.data());
                    return true;
                }
            }

            bool subj_matched = false;

            if (ritem)
            {
                // check if already existing study route subject and current (iterate) route subject does match
                switch (entry.subject)
                {
                    case somi::props::RouteEntry::Subject::kRsubjStudy:
                    {
                        const somi::dsi::node* psubjects = ritem->findSubStr("subjects");
                        if (psubjects)
                        {
                            if (psubjects->findStr(study_uid))
                            {
                                subj_matched = true;
                            }
                        }
                    }
                    break;
                    case somi::props::RouteEntry::Subject::kRsubjSeries:
                    {
                        const somi::dsi::node* psubjects = ritem->findSubStr("subjects");
                        if (psubjects)
                        {
                            if (psubjects->findStr(series_uid))
                            {
                                subj_matched = true;
                            }
                        }
                    }
                    break;
                    case somi::props::RouteEntry::Subject::kRsubjImage:  // TODO: check
                        [[fallthrough]];
                    default:
                        break;
                }
            }

            // continue to work with this (iterate) route if
            // rule is enabled
            // AND
            // (
            // route is already exists in study params and incoming object subject is matched
            // OR
            // net parameters of incoming object matched and route rule conditions matched to incoming object
            // )

            bool rule_result = false;
            int64_t rule_delay = 0;
            if (entry.enabled && !subj_matched)
            {
                for (;;)
                {
                    somi::net::Addresses _routeSrcAddresses(
                        static_cast<somi::net::AddressResolver*>(getAES()->getRemoteAEManager())->resolve(entry.srcAddress));
                    if (!_routeSrcAddresses.matches_any(mo.getNetworkParams().callingAddress()))
                    {
                        _somiVLLOG_DEBUG(cid_log,
                            "src address matching: %s!=%s",
                            mo.getNetworkParams().callingAddress().toString().c_str(),
                            _routeSrcAddresses.toString().c_str());
                        break;
                    }

                    somi::net::Addresses _routeLocalAddresses(getAES()->getLocalAEManager()->resolve(entry.localAddress));
                    if (!_routeLocalAddresses.matches_any(mo.getNetworkParams().calledAddress()))
                    {
                        _somiVLLOG_DEBUG(cid_log,
                            "local address matching: %s!=%s",
                            mo.getNetworkParams().calledAddress().toString().c_str(),
                            _routeLocalAddresses.toString().c_str());
                        break;
                    }
                    if (!entry.condition.empty())
                    {
                        somi::net::Addresses addresses(static_cast<somi::net::AddressResolver*>(getAES()->getRemoteAEManager())
                                                           ->resolve(entry.dstAddress));

                        somi::data::object mo_local;
                        mo_local.attach(mo);

                        if (addresses.size())
                        {
                            mo_local.setNetworkParams().destAddress(addresses.address(0));
                        }

                        int64_t timeUntilTruth;
                        time_t event_time = time(0), event_horizon = event_time + 364 * 24 * 60 * 60;

                        somi::data::AutomationContainer data;
                        data.insert(&mo_local, "dicom", 0);

                        somi::condition::Context context(&data, event_time, event_horizon, this, somi::lua::getFactory());
                        OFCondition rc = entry.condition.solve(context, timeUntilTruth);
                        if (rc.bad())
                        {
                            _somiVLLOG_ERR(cid_log,
                                "Failed to execute condition: %s, %s. Routing failed!",
                                std::string(entry.condition).c_str(),
                                rc.text());
                            return true;
                        }

                        if (timeUntilTruth < 0)
                        {
                            rule_result = false;
                        }
                        else if (timeUntilTruth == 0)
                        {
                            rule_result = true;
                            rule_delay = 0;
                        }
                        else
                        {
                            if (entry.queueingDelayEnabled)
                            {
                                rule_result = true;
                                rule_delay = timeUntilTruth;
                            }
                            else
                            {
                                rule_result = false;
                            }
                        }
                    }
                    else
                    {
                        rule_result = true;
                    }
                    break;
                }
            }

            if (entry.enabled && (subj_matched || rule_result))
            {
                if (1 /*local_port != ptr->get_routeDstPort() || local_ae != ptr->get_routeDstAE() || ptr->get_routeDstHost() != "127.0.0.1"*/)
                {
                    hasUpdatedPaths = true;

                    uint64_t now = getTimeMilliseconds();

                    somi::net::Addresses dst_addresses
                        = static_cast<somi::net::AddressResolver*>(getAES()->getRemoteAEManager())->resolve(entry.dstAddress);

                    if (dst_addresses.size() == 0 || !dst_addresses.address(0).defined())
                    {
                        _somiVLLOG_ERR(cid_log,
                            "Can not create or update route path %s for study %s: invalid destination addresses '%s'",
                            entry.uid.c_str(),
                            study_uid.c_str(),
                            dst_addresses.toString().c_str());
                        return true;
                    }

                    if (ritem)
                    {
                        // this routing path is already exists, time to check what to do with duplicated study
                        if (duplicate_study && entry.duplicates == somi::props::RouteEntry::Duplicates::kAll)
                        {
                            //  whole study is duplicated, move current path tree to log entry
                            OFDateTime dateTime;
                            std::string logUid;

                            dateTime.setCurrentDateTime();
                            dateTime.getISOFormattedDateTime(logUid, true, true, true, true, true);

                            logUid = "log " + logUid + "_" + entry.uid;

                            paths.move(entry.uid, logUid);

                            const somi::dsi::node* pitem = ritem;

                            ritem = paths.setMap(entry.uid);
                            ritem->add64("delay", rule_delay);
                            ritem->add("callee", dst_addresses.address(0).toString());
                            ritem->add("priority", static_cast<int>(entry.priority));

                            ritem->add("subject", subjname);
                            ritem->add64("added", now);

                            // copy previous list of subjects
                            const somi::dsi::node* psubjects = pitem->findSubStr("subjects");
                            if (psubjects)
                            {
                                somi::dsi::node* nsubjects = ritem->setMap("subjects");

                                if (nsubjects)
                                {
                                    nsubjects->copy(*psubjects, NULL, false);
                                }
                            }

                            hasNewPaths = true;
                            _somiVLLOG_WARN(cid_log, "Force to re-route duplicated study %s", study_uid.c_str());
                        }
                        else if (duplicate_image && entry.duplicates == somi::props::RouteEntry::Duplicates::kOnlydups)
                        {
                            // this routing path is already exists, time to check what to do with duplicated object
                            //  specific object is duplicated
                            // for now just remove previous route status for this object TODO: save it to history node
                            ritem->remove(image_uid);
                            _somiVLLOG_WARN(
                                cid_log, "Force to re-route duplicated object %s:%s", study_uid.c_str(), image_uid.c_str());
                        }
                    }

                    // prevent infinite loops (disabled for now need better alg)
                    if (!ritem)
                    {
                        ritem = paths.setMap(entry.uid);
                        ritem->add64("delay", rule_delay);
                        ritem->add("callee", dst_addresses.address(0).toString());
                        ritem->add("priority", static_cast<int>(entry.priority));

                        ritem->add("subject", subjname);
                        ritem->add64("added", now);

                        hasNewPaths = true;
                    }

                    ritem->add64("updated", now);

                    somi::dsi::node* rsubjs = ritem->findSubStr("subjects");
                    if (!rsubjs)
                    {
                        rsubjs = ritem->setMap("subjects");
                        rsubjs->add(subj, "");
                    }
                    else
                        rsubjs->add(subj, "");
                }
            }
            return true;
        });

    return true;
}

void SomiRouteManager::updateNumErrors(const index_type& index, unsigned long value)
{
    if (value != 0)
    {
        getPropertiesManager()->persistence().get_routeTable().update(index,
            [value]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
            {
                using EntryType = std::remove_cvref_t<decltype(entry)>;
                entry.errors += static_cast<unsigned int>(value);
                change_mask.set(EntryType::FieldIndex::Errors);
                entry.lastErrorDate = std::time(nullptr);
                change_mask.set(EntryType::FieldIndex::LastErrorDate);
                return true;
            });

        getPropertiesManager()->persistence().get_routeErrors().set(
            [&value](auto& scalar) -> bool
            {
                scalar.routeErrors += static_cast<unsigned int>(value);
                return true;
            });

        getPropertiesManager()->persistence().get_routeLastErrorTime().set(
            [](auto& scalar) -> bool
            {
                scalar.routeLastErrorTime = std::time(nullptr);
                return true;
            });
    }
}

void SomiRouteManager::updateDICOMRouted(const index_type& index, unsigned long studies, unsigned long images)
{
    if (studies != 0 || images != 0)
        getPropertiesManager()->persistence().get_routeTable().update(index,
            [studies, images]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
            {
                using EntryType = std::remove_cvref_t<decltype(entry)>;
                entry.objectsRouted += images;
                change_mask.set(EntryType::FieldIndex::ObjectsRouted);
                entry.studiesRouted += studies;
                change_mask.set(EntryType::FieldIndex::StudiesRouted);
                return true;
            });

    if (images != 0)
        getPropertiesManager()->persistence().get_routeObjectsRouted().set(
            [images](auto& scalar) -> bool
            {
                scalar.routeObjectsRouted += images;
                return true;
            });

    if (studies != 0)
        getPropertiesManager()->persistence().get_routeStudiesRouted().set(
            [studies](auto& scalar) -> bool
            {
                scalar.routeStudiesRouted += studies;
                return true;
            });
}

void SomiRouteManager::updateNetworkStatistic([[maybe_unused]] uint64_t received,
    [[maybe_unused]] uint64_t receive_time,
    uint64_t sent,
    [[maybe_unused]] uint64_t sent_orig,
    uint64_t transmit_time)
{
    if (sent)
        getPropertiesManager()->persistence().get_routeBytesRouted().update(
            [sent](auto& scalar) -> bool
            {
                scalar.routeBytesRouted += sent;
                return true;
            });

    if (transmit_time)
        getPropertiesManager()->persistence().get_routeTransferTime().update(
            [transmit_time](auto& scalar) -> bool
            {
                scalar.routeTransferTime += transmit_time;
                return true;
            });
}

void SomiRouteManager::updateTableNetworkStatistic(
    unsigned long index, uint64_t received, uint64_t receive_time, uint64_t sent, uint64_t sent_orig, uint64_t transmit_time)
{
    getPropertiesManager()->persistence().get_routeTable().update(index,
        [=]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
        {
            using EntryType = std::remove_cvref_t<decltype(entry)>;
            somi::props::add_and_track(EntryType::Fields::TransmitTime, entry, transmit_time, change_mask);
            somi::props::add_and_track(EntryType::Fields::ReceiveTime, entry, receive_time, change_mask);
            somi::props::add_and_track(EntryType::Fields::BytesReceived, entry, received, change_mask);
            somi::props::add_and_track(EntryType::Fields::BytesSent, entry, sent, change_mask);
            somi::props::add_and_track(EntryType::Fields::BytesOriginated, entry, sent_orig, change_mask);
            return true;
        });
}
