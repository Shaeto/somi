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

#ifndef NSSOMI_PRIORS_RULES_H
#define NSSOMI_PRIORS_RULES_H

#include <mutex>
#include <list>
#include <unordered_map>

#include <somi/net/address.h>
#include <somi/parallel/worker.h>
#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/priortable.h>

class SomiScheduledPriorPullerParameters : public SomiLogger
{
public:
    SomiScheduledPriorPullerParameters(
        const somi::props::PriorTable::index_type& index, const somi::props::PriorTable::entry_type& entry)
    : m_index(index)
    , m_entry(entry)
    {
    }

    const somi::props::PriorTable::index_type& getIndex() const
    {
        return m_index;
    }

    const somi::props::PriorTable::entry_type& getEntry() const
    {
        return m_entry;
    }

    std::string getSourceScript() const;

private:
    somi::props::PriorTable::index_type m_index;
    somi::props::PriorTable::entry_type m_entry;
};

class SomiPriorManager : public somi::TableManager<somi::props::PriorTable>,
                         public somi::parallel::activemanager,
                         public SomiLogger
{
public:
    SomiPriorManager(unsigned int max_workers, somi::props::PriorTable& table);

    ~SomiPriorManager() override;

    bool fetch(const std::string& name, const somi::data::object& mo);

    bool fetch(const index_type& index, const entry_type& entry, bool skipMatching, const somi::data::object& mo);

    bool hasScheduled(const entry_type& entry, unsigned int minute, unsigned int hour, unsigned int day, unsigned int month, unsigned int dayofweek) const;

    bool hasScheduled(const entry_type& entry, time_t schedule_time) const;

    void addRequestedStudy(const std::string& study_uid);

    bool checkRequestedStudy(const std::string& study_uid) const;

    static std::string entryName(const index_type& index, const entry_type& entry);

private:
    uint64_t m_requested_studies_last_check;
    uint64_t m_nextScheduledPullerCheck;

    std::unordered_map<std::string, uint64_t> m_requested_studies;

    std::list<SomiScheduledPriorPullerParameters> m_tasks;

    void workBegin() override final;

    void manage() override final;

    void workDone() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t) override final;
};

#endif  // NSSOMI_PRIORS_RULES_H