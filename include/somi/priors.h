/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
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

    bool hasScheduled(const entry_type& entry, int minute, int hour, int day, int month, int dayofweek) const;

    bool hasScheduled(const entry_type& entry, time_t schedule_time) const;

    void addRequestedStudy(const std::string& study_uid);

    bool checkRequestedStudy(const std::string& study_uid) const;

    static std::string entryName(const index_type& index, const entry_type& entry);

private:
    uint64_t m_requested_studies_last_check;
    uint64_t m_nextScheduledPullerCheck;

    std::unordered_map<std::string, time_t> m_requested_studies;

    std::list<SomiScheduledPriorPullerParameters> m_tasks;

    void workBegin() override final;

    void manage() override final;

    void workDone() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t) override final;
};

#endif  // NSSOMI_PRIORS_RULES_H