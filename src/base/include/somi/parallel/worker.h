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
