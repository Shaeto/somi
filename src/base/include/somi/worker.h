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

#ifndef NSSOMI_WORKERS_H
#define NSSOMI_WORKERS_H

#include <dcmtk/ofstd/ofcond.h>

#include <atomic>
#include <list>
#include <memory>
#include <functional>

namespace somi
{

class worker
{
public:
    // тип значения идентификатора работника
    typedef uint64_t worker_id_t;

public:
    worker(worker_id_t id);

    virtual ~worker();

    bool isWorkDone() const
    {
        return m_work_done.load(std::memory_order_relaxed);
    }

    virtual int start(std::string_view name = "");

    virtual void stop()
    {
        cancel();
        join();
    }

    virtual int join() = 0;

    virtual void cancel()
    {
        m_work_cancelled.store(true, std::memory_order_relaxed);
    }

    bool cancelled() const
    {
        return m_work_cancelled.load(std::memory_order_relaxed);
    }

    uint64_t getUptimeStarted() const
    {
        return m_work_started;
    }

    worker_id_t getWorkerID() const
    {
        return m_work_id;
    }

    worker& setWorkerID(worker_id_t id)
    {
        m_work_id = id;
        return *this;
    }

protected:
    virtual void workBegin();

    virtual void run() = 0;

    virtual void workDone();

private:
    std::atomic<bool> m_work_done;
    std::atomic<bool> m_work_cancelled;
    uint64_t m_work_started;
    worker_id_t m_work_id;
};

class manager
{
public:
    manager(unsigned int max_workers);

    virtual ~manager();

    unsigned int getMaxNumWorkers() const
    {
        return m_max_workers;
    }

    void setMaxNumWorkers(unsigned int num)
    {
        m_max_workers = num;
    }

    virtual size_t numOfWorkers() const;

    virtual size_t numActiveWorkers() const;

    virtual size_t numVacantSlots() const;

    virtual unsigned long long numFinishedWorkers() const;

    virtual size_t getNumSlowWorkers(unsigned int limit_sec) const;

    virtual bool cancelWorker(worker::worker_id_t id);

    virtual void manage();

    virtual bool getWorker(worker::worker_id_t id, std::function<void(somi::worker&)> reader);

    virtual bool getWorker(worker::worker_id_t id, std::function<void(const somi::worker&)> reader) const;

    virtual void enumWorkers(std::function<bool(somi::worker&)> reader);

    virtual void enumWorkers(std::function<bool(const somi::worker&)> reader) const;

    virtual void joinAllWorkers();

    virtual void cancelAllWorkers();

    virtual void freeAllWorkers();

protected:
    unsigned int m_last_known_number_of_workers;
    unsigned long long m_number_finished_workers;

    virtual std::unique_ptr<somi::worker> makeNextWorker([[maybe_unused]] worker::worker_id_t id)
    {
        return nullptr;
    }

    virtual void onWorkFinish(const somi::worker& w);

private:
    std::list<std::unique_ptr<worker>> m_workers;

    volatile unsigned int m_max_workers;

    unsigned int m_worker_uniq_id;

    bool hasFreeSlots() const;

    void freeFinishedWorkers();

    void addNewWorkers();
};

}
#endif  /// NSSOMI_WORKERS_H
