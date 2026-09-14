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

#ifndef NSSOMI_PARALLEL_WORKERS_H
#define NSSOMI_PARALLEL_WORKERS_H

#include <somi/worker.h>

#include <memory>
#include <mutex>
#include <thread>
#include <semaphore>

namespace somi
{

namespace parallel
{

class waiting
{
public:
    waiting(unsigned int cycle_time_ms) : m_waiting_semaphore(0), m_waiting_cycle_time_ms(cycle_time_ms)
    {
    }

    virtual ~waiting()
    {
    }

    bool wait() noexcept
    {
        try
        {
            return m_waiting_semaphore.try_acquire_for(std::chrono::milliseconds(m_waiting_cycle_time_ms));
        }
        catch (...)
        {
        }
        return false;
    }

    bool try_wait() noexcept
    {
        return m_waiting_semaphore.try_acquire();
    }

    void wakeup()
    {
        m_waiting_semaphore.release();
    }

    unsigned int waiting_cycle_time_ms() const
    {
        return m_waiting_cycle_time_ms;
    }

private:
    // семафор для организации ожидания
    std::binary_semaphore m_waiting_semaphore;
    // максимальная длительность цикла ожидания (миллисекунды)
    unsigned int m_waiting_cycle_time_ms;
};

class worker : public somi::worker
{
public:
    worker(somi::worker::worker_id_t id);

    ~worker() override;

    int start(std::string_view name = "") override;

    int join() override;

private:
    std::unique_ptr<std::thread> m_worker_thread;
};

class fworker : public somi::parallel::worker
{
public:
    typedef std::function<void(somi::worker&)> func;

public:
    fworker(somi::worker::worker_id_t id, func f);

private:
    func m_f;

    void run() override final;
};

class manager : public somi::manager
{
public:
    manager(unsigned int max_workers);

    ~manager() override;

    size_t numOfWorkers() const override;

    size_t numActiveWorkers() const override;

    size_t numVacantSlots() const override;

    unsigned long long numFinishedWorkers() const override;

    size_t getNumSlowWorkers(unsigned int limit_sec) const override;

    bool cancelWorker(somi::worker::worker_id_t id) override;

    void cancelAllWorkers() override;

    void freeAllWorkers() override;

    void joinAllWorkers() override;

    bool getWorker(somi::worker::worker_id_t id, std::function<void(somi::worker&)> reader) override;

    bool getWorker(somi::worker::worker_id_t id, std::function<void(const somi::worker&)> reader) const override;

    void enumWorkers(std::function<bool(somi::worker&)> reader) override;

    void enumWorkers(std::function<bool(const somi::worker&)> reader) const override;

    std::unique_lock<std::mutex> acquireManagerWriteLock() const;

    std::unique_lock<std::mutex> acquireManagerReadLock() const;

protected:
    void manage() override;

private:
    mutable std::mutex m_manager_mutex;
};

class activemanager : public somi::parallel::manager, public somi::parallel::worker, public somi::parallel::waiting
{
public:
    activemanager(unsigned int max_workers, unsigned int manage_cycle_time_ms);

    ~activemanager() override;

    void wakeUpManager()
    {
        wakeup();
    }

    void cancel() override;

    int join() override;

protected:
    void run() override final;
};

}
}
#endif  /// NSSOMI_PARALLEL_WORKERS_H
