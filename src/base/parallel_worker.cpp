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

#include <somi/parallel/worker.h>
#include <stddef.h>
#include <somi/worker.h>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <string_view>
#include <thread>

namespace somi
{

namespace parallel
{

worker::worker(somi::worker::worker_id_t id) : somi::worker(id)
{
}

worker::~worker()
{
    if (m_worker_thread && m_worker_thread->joinable())
    {
        // попытка аварийной остановки
        try
        {
            somi::worker::cancel();
            m_worker_thread->join();
        }
        catch (...)
        {
        }
    }
}

int worker::start([[maybe_unused]] std::string_view name)
{
    workBegin();

    m_worker_thread = std::make_unique<std::thread>(
        [this]()
        {
            run();
            workDone();
        });

    return 0;
}

int worker::join()
{
    if (!m_worker_thread)
        return -1;

    try
    {
        m_worker_thread->join();
    }
    catch (const std::exception& e)
    {
        return -1;
    }

    return 0;
}

fworker::fworker(somi::worker::worker_id_t id, func f) : somi::parallel::worker(id), m_f(f)
{
}

void fworker::run()
{
    if (m_f)
        m_f(*this);
}

manager::manager(unsigned int max_workers) : somi::manager(max_workers)
{
}

manager::~manager()
{
    somi::parallel::manager::freeAllWorkers();
}

void manager::manage()
{
    auto lock = acquireManagerWriteLock();
    somi::manager::manage();
}

void manager::cancelAllWorkers()
{
    auto lock = acquireManagerWriteLock();
    somi::manager::cancelAllWorkers();
}

void manager::freeAllWorkers()
{
    auto lock = acquireManagerWriteLock();
    somi::manager::freeAllWorkers();
}

void manager::joinAllWorkers()
{
    auto lock = acquireManagerWriteLock();
    somi::manager::joinAllWorkers();
}

size_t manager::numOfWorkers() const
{
    auto lock = acquireManagerReadLock();

    return somi::manager::numOfWorkers();
}

size_t manager::numActiveWorkers() const
{
    auto lock = acquireManagerReadLock();

    return somi::manager::numActiveWorkers();
}

size_t manager::numVacantSlots() const
{
    auto lock = acquireManagerReadLock();

    return somi::manager::numVacantSlots();
}

unsigned long long manager::numFinishedWorkers() const
{
    auto lock = acquireManagerReadLock();

    return somi::manager::numFinishedWorkers();
}

size_t manager::getNumSlowWorkers(unsigned int limit_sec) const
{
    auto lock = acquireManagerReadLock();

    return somi::manager::getNumSlowWorkers(limit_sec);
}

bool manager::cancelWorker(somi::worker::worker_id_t id)
{
    auto lock = acquireManagerWriteLock();

    return somi::manager::cancelWorker(id);
}

bool manager::getWorker(somi::worker::worker_id_t id, std::function<void(somi::worker&)> reader)
{
    auto lock = acquireManagerWriteLock();

    return somi::manager::getWorker(id, reader);
}

bool manager::getWorker(somi::worker::worker_id_t id, std::function<void(const somi::worker&)> reader) const
{
    auto lock = acquireManagerReadLock();

    return somi::manager::getWorker(id, reader);
}

void manager::enumWorkers(std::function<bool(somi::worker&)> reader)
{
    auto lock = acquireManagerWriteLock();

    return somi::manager::enumWorkers(reader);
}

void manager::enumWorkers(std::function<bool(const somi::worker&)> reader) const
{
    auto lock = acquireManagerReadLock();

    return somi::manager::enumWorkers(reader);
}

std::unique_lock<std::mutex> manager::acquireManagerWriteLock() const
{
    std::unique_lock<std::mutex> lock(m_manager_mutex);
    return lock;
}

std::unique_lock<std::mutex> manager::acquireManagerReadLock() const
{
    std::unique_lock<std::mutex> lock(m_manager_mutex);
    return lock;
}

activemanager::activemanager(unsigned int max_workers, unsigned int manage_cycle_time_ms)
: somi::parallel::manager(max_workers)
, somi::parallel::worker(0)
, somi::parallel::waiting(manage_cycle_time_ms)
{
}

activemanager::~activemanager()
{
    somi::parallel::activemanager::cancel();
    somi::parallel::activemanager::join();
}

void activemanager::run()
{
    while (!cancelled())
    {
        manage();
        wait();
    }
}

void activemanager::cancel()
{
    cancelAllWorkers();
    somi::parallel::worker::cancel();
    wakeUpManager();
}

int activemanager::join()
{
    joinAllWorkers();
    return somi::parallel::worker::join();
}

}
}
