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

#ifndef NSSOMI_STATISTICS_MANAGER_H
#define NSSOMI_STATISTICS_MANAGER_H

#include <chrono>
#include <somi/parallel/worker.h>
#include <somi/logfactory.h>
#include <somi/interface/statistics.h>
#include <somi/properties/statkeytable.h>

namespace somi
{
namespace metrics
{
class System;
}
}

class SomiStatKeyManager : public somi::parallel::activemanager, public SomiLogger, public somi::stats::IStatistician
{
public:
    typedef somi::props::StatKeyTable::index_type index_type;
    typedef somi::props::StatKeyTable::entry_type entry_type;

    SomiStatKeyManager(unsigned int max_workers);

    ~SomiStatKeyManager() override;

    bool open();

    bool analyze(std::string_view trigger_id, const somi::data::object& mo) const override;

    unsigned int getCount() const;

private:
    std::unique_ptr<somi::metrics::System> m_system;
    std::chrono::steady_clock::time_point update_system_last_time_;
    std::chrono::milliseconds update_system_freq_;

    // вычисляет нужно ли обновлять состояние системных метрик
    bool getUpdateSystem();

private:
    void manage() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t) override final;
};

#endif  // NSSOMI_STATISTICS_MANAGER_H