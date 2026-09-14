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

#include <somi/worker.h>
#include <somi/utils/utils.h>
#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <atomic>
#include <functional>
#include <list>
#include <memory>
#include <string_view>
#include <utility>

namespace somi
{

worker::worker(uint64_t id) : m_work_done(false), m_work_cancelled(false), m_work_started(0), m_work_id(id)
{
}

worker::~worker()
{
    somi::worker::workDone();
}

int worker::start([[maybe_unused]] std::string_view name)
{
    workBegin();
    run();
    workDone();

    return 0;
}

void worker::workBegin()
{
    m_work_done.store(false, std::memory_order_relaxed);
    m_work_started = getUpTimeSeconds();
}

void worker::workDone()
{
    m_work_done.store(true, std::memory_order_relaxed);
}

manager::manager(unsigned int max_workers)
{
    m_max_workers = max_workers;
    m_worker_uniq_id = 0;
    m_last_known_number_of_workers = 0;
    m_number_finished_workers = 0;
}

manager::~manager()
{
    somi::manager::freeAllWorkers();
}

void manager::manage()
{
    freeFinishedWorkers();
    addNewWorkers();
}

void manager::addNewWorkers()
{
    std::unique_ptr<worker> nw;
    while (hasFreeSlots() && (nw = makeNextWorker(m_worker_uniq_id)))
    {
        m_worker_uniq_id++;
        m_workers.push_back(std::move(nw));
        m_workers.back()->start();
        m_last_known_number_of_workers++;
    }
}

void manager::cancelAllWorkers()
{
    for (auto& w : m_workers)
    {
        if (w)
        {
            if (!w->isWorkDone())
            {
                w->cancel();
            }
        }
    }
}

void manager::freeAllWorkers()
{
    // сначала останавливаем все активные работы
    for (auto& w : m_workers)
    {
        if (w)
        {
            if (!w->isWorkDone())
                w->cancel();
        }
    }
    // теперь ждём их завершения
    for (auto& w : m_workers)
    {
        if (w)
        {
            w->join();
        }
    }
    // в этом месте все работники остановлены, работы закончены, можно чистить
    m_workers.clear();
    m_last_known_number_of_workers = 0;
}

void manager::joinAllWorkers()
{
    // ждём завершения всех работников
    for (auto& w : m_workers)
    {
        if (w)
        {
            w->join();
        }
    }
}

void manager::onWorkFinish([[maybe_unused]] const worker& w)
{
}

void manager::freeFinishedWorkers()
{
    m_last_known_number_of_workers = 0;

    for (auto it = m_workers.begin(); it != m_workers.end();)
    {
        if (*it)
        {
            if ((*it)->isWorkDone())
            {
                (*it)->join();
                onWorkFinish(*(it->get()));
                it = m_workers.erase(it);
                m_number_finished_workers++;
                continue;
            }
            else
                m_last_known_number_of_workers++;
            it++;
        }
        else
            it = m_workers.erase(it);
    }
}

bool manager::cancelWorker(uint64_t id)
{
    return somi::manager::getWorker(id,
        [](auto& worker) -> void
        {
            worker.cancel();
        });
}

bool manager::getWorker(uint64_t id, std::function<void(somi::worker&)> reader)
{
    const auto find_it = std::find_if(m_workers.cbegin(),
        m_workers.cend(),
        [&id](const auto& worker)
        {
            return worker && (worker->getWorkerID() == id);
        });

    if (find_it == m_workers.cend())
        return false;

    somi::worker* wptr = find_it->get();
    if (wptr == nullptr)
        return false;

    if (reader)
        reader(*wptr);
    return true;
}

bool manager::getWorker(uint64_t id, std::function<void(const somi::worker&)> reader) const
{
    const auto find_it = std::find_if(m_workers.cbegin(),
        m_workers.cend(),
        [&id](const auto& worker)
        {
            return worker && (worker->getWorkerID() == id);
        });

    if (find_it == m_workers.cend())
        return false;

    const somi::worker* wptr = find_it->get();
    if (wptr == nullptr)
        return false;

    if (reader)
        reader(*wptr);
    return true;
}

void manager::enumWorkers(std::function<bool(somi::worker&)> reader)
{
    if (!reader)
        return;

    for (auto& worker : m_workers)
    {
        if (worker)
        {
            if (!reader(*(worker.get())))
                break;
        }
    }
}

void manager::enumWorkers(std::function<bool(const somi::worker&)> reader) const
{
    if (!reader)
        return;

    for (const auto& worker : m_workers)
    {
        if (worker)
        {
            if (!reader(*(worker.get())))
                break;
        }
    }
}

size_t manager::numOfWorkers() const
{
    return m_workers.size();
}

size_t manager::numActiveWorkers() const
{
    return static_cast<size_t>(std::count_if(m_workers.cbegin(),
        m_workers.cend(),
        [](const auto& worker)
        {
            return worker && !worker->isWorkDone();
        }));
}

size_t manager::numVacantSlots() const
{
    size_t now = numOfWorkers();
    return m_max_workers >= now ? (m_max_workers - now) : 0;
}

unsigned long long manager::numFinishedWorkers() const
{
    return m_number_finished_workers;
}

bool manager::hasFreeSlots() const
{
    return m_workers.size() < m_max_workers;
}

size_t manager::getNumSlowWorkers(unsigned int limit_sec) const
{
    auto uptime = getUpTimeSeconds();
    size_t slow_workers = 0;

    for (const auto& worker : m_workers)
    {
        if (worker && !worker->isWorkDone())
        {
            auto workerStartedAt = worker->getUptimeStarted();

            if (workerStartedAt && ((uptime - workerStartedAt) > limit_sec))
            {
                slow_workers++;
            }
        }
    }
    return slow_workers;
}

}
