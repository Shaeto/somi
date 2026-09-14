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

#include <somi/tests/test.h>
#include <somi/parallel/worker.h>
#include <somi/utils/utils.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/oflog/logmacro.h>
#include <stdint.h>
#include <somi/worker.h>
#include <cstdlib>
#include <ctime>
#include <atomic>
#include <chrono>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <ostream>
#include <string>
#include <thread>

extern OFLogger testLogger;

// тестирования исполнения очереди заданий прибавления и вычитания единицы к величине
// менеджер и работники в своих личных нитках
NSTEST(PARALLEL_WORKERS_1)
{
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    // максимальное количество параллельных исполнителей
    const int max_parallel_workers = 10;

    // количество заданий в очереди
    const int num_tasks = 1000;

    static std::atomic<int> sum(0);
    static std::atomic<int> checksum(0);

    class test_worker : public somi::parallel::worker
    {
    public:
        test_worker(uint64_t id, std::function<void()> f) : somi::parallel::worker(id), m_F(f)
        {
        }

    private:
        void run() override
        {
            if (m_F)
                m_F();
        }

    private:
        std::function<void()> m_F;
    };

    class manager : public somi::parallel::activemanager
    {
    public:
        manager() : somi::parallel::activemanager(max_parallel_workers, 1)
        {
            for (unsigned int i = 0; i < num_tasks; i++)
            {
                char t = (rand() % 2) ? '+' : '-';
                m_tasks.push_back(t);
                if (t == '+')
                    checksum++;
                else
                    checksum--;
            }
        }

        size_t get_num_tasks()
        {
            std::unique_lock locker(m_task_mutex);
            return m_tasks.size();
        }

    private:
        std::mutex m_task_mutex;
        std::list<char> m_tasks;

        std::unique_ptr<somi::worker> makeNextWorker(uint64_t id) override final
        {
            std::unique_lock locker(m_task_mutex);

            if (m_tasks.empty())
                return nullptr;

            char task = m_tasks.front();
            m_tasks.pop_front();

            return std::make_unique<test_worker>(id,
                [task]()
                {
                    if (task == '+')
                        sum++;
                    else
                        sum--;
                });
        }
    } mgr;

    mgr.start();
    for (int i = 0; i < 1000; i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (mgr.get_num_tasks() == 0 && mgr.numOfWorkers() == 0)
            break;
    }
    NSCHECK(mgr.numActiveWorkers() == 0);
    mgr.cancel();
    mgr.join();

    OFLOG_INFO(testLogger, "SUM = " << (int) sum << ", CHECKSUM = " << (int) checksum);
    NSCHECK((int) sum == (int) checksum);

    mgr.freeAllWorkers();
    NSCHECK(mgr.numOfWorkers() == 0);

    return 0;
}

// тестирования исполнения очереди заданий прибавления и вычитания единицы к величине
// менеджер и работники в своих личных нитках, вариант с исполнением функционального работника
NSTEST(PARALLEL_WORKERS_1F)
{
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    // максимальное количество параллельных исполнителей
    const int max_parallel_workers = 10;

    // количество заданий в очереди
    const int num_tasks = 1000;

    static std::atomic<int> sum(0);
    static std::atomic<int> checksum(0);

    class manager : public somi::parallel::activemanager
    {
    public:
        manager() : somi::parallel::activemanager(max_parallel_workers, 1)
        {
            for (unsigned int i = 0; i < num_tasks; i++)
            {
                char t = (rand() % 2) ? '+' : '-';
                m_tasks.push_back(t);
                if (t == '+')
                    checksum++;
                else
                    checksum--;
            }
        }

        size_t get_num_tasks()
        {
            std::unique_lock locker(m_task_mutex);
            return m_tasks.size();
        }

    private:
        std::mutex m_task_mutex;
        std::list<char> m_tasks;

        std::unique_ptr<somi::worker> makeNextWorker(uint64_t id) override final
        {
            std::unique_lock locker(m_task_mutex);

            if (m_tasks.empty())
                return nullptr;

            char task = m_tasks.front();
            m_tasks.pop_front();

            return std::make_unique<somi::parallel::fworker>(id,
                [task](auto&)
                {
                    if (task == '+')
                        sum++;
                    else
                        sum--;
                });
        }
    } mgr;

    mgr.start();
    for (int i = 0; i < 1000; i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (mgr.get_num_tasks() == 0 && mgr.numOfWorkers() == 0)
            break;
    }
    NSCHECK(mgr.numActiveWorkers() == 0);
    mgr.cancel();
    mgr.join();

    OFLOG_INFO(testLogger, "SUM = " << (int) sum << ", CHECKSUM = " << (int) checksum);
    NSCHECK((int) sum == (int) checksum);

    mgr.freeAllWorkers();
    NSCHECK(mgr.numOfWorkers() == 0);

    return 0;
}

// тестирования исполнения очереди заданий прибавления и вычитания единицы к величине
// менеджер и работники в единой на всех отдельной нити
NSTEST(PARALLEL_WORKERS_2)
{
    // максимальное количество параллельных исполнителей
    const int max_parallel_workers = 10;

    // количество заданий в очереди
    const int num_tasks = 1000;

    static std::atomic<int> sum(0);
    static std::atomic<int> checksum(0);

    class test_worker : public somi::worker
    {
    public:
        test_worker(uint64_t id, std::function<void()> f) : somi::worker(id), m_F(f)
        {
        }

        int join() override
        {
            return 0;
        }

    private:
        void run() override
        {
            if (m_F)
                m_F();
        }

    private:
        std::function<void()> m_F;
    };

    class manager : public somi::parallel::activemanager
    {
    public:
        manager() : somi::parallel::activemanager(max_parallel_workers, 1)
        {
            for (unsigned int i = 0; i < num_tasks; i++)
            {
                char t = (rand() % 2) ? '+' : '-';
                m_tasks.push_back(t);
                if (t == '+')
                    checksum++;
                else
                    checksum--;
            }
        }

        size_t get_num_tasks()
        {
            std::unique_lock locker(m_task_mutex);
            return m_tasks.size();
        }

    private:
        std::mutex m_task_mutex;
        std::list<char> m_tasks;

        std::unique_ptr<somi::worker> makeNextWorker(uint64_t id) override final
        {
            std::unique_lock locker(m_task_mutex);

            if (m_tasks.empty())
                return nullptr;

            char task = m_tasks.front();
            m_tasks.pop_front();

            return std::make_unique<test_worker>(id,
                [task]()
                {
                    if (task == '+')
                        sum++;
                    else
                        sum--;
                });
        }
    } mgr;

    mgr.start();
    for (int i = 0; i < 100; i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (mgr.get_num_tasks() == 0 && mgr.numActiveWorkers() == 0)
            break;
    }
    NSCHECK(mgr.numActiveWorkers() == 0);
    mgr.cancel();
    mgr.join();

    OFLOG_INFO(testLogger, "SUM = " << (int) sum << ", CHECKSUM = " << (int) checksum);
    NSCHECK((int) sum == (int) checksum);

    mgr.freeAllWorkers();
    NSCHECK(mgr.numOfWorkers() == 0);

    return 0;
}

// тестирования исполнения очереди заданий прибавления и вычитания единицы к величине
// менеджер и работники исполняются в контексте вызывающего
NSTEST(SIMPLE_WORKERS_1)
{
    // максимальное количество параллельных исполнителей
    const int max_workers = 10;

    // количество заданий в очереди
    const int num_tasks = 1000;

    static int sum = 0;
    static int checksum = 0;

    class test_worker : public somi::worker
    {
    public:
        test_worker(uint64_t id, std::function<void()> f) : somi::worker(id), m_F(f)
        {
        }

        int join() override
        {
            return 0;
        }

    private:
        void run() override
        {
            if (m_F)
                m_F();
        }

    private:
        std::function<void()> m_F;
    };

    class manager : public somi::manager
    {
    public:
        manager() : somi::manager(max_workers)
        {
            for (unsigned int i = 0; i < num_tasks; i++)
            {
                char t = (rand() % 2) ? '+' : '-';
                m_tasks.push_back(t);
                if (t == '+')
                    checksum++;
                else
                    checksum--;
            }
        }

        size_t get_num_tasks() const
        {
            return m_tasks.size();
        }

    private:
        std::list<char> m_tasks;

        std::unique_ptr<somi::worker> makeNextWorker(uint64_t id) override final
        {
            if (m_tasks.empty())
                return nullptr;

            char task = m_tasks.front();
            m_tasks.pop_front();

            return std::make_unique<test_worker>(id,
                [task]()
                {
                    if (task == '+')
                        sum++;
                    else
                        sum--;
                });
        }
    } mgr;

    auto sut = getUpTimeMilliseconds();

    while (mgr.get_num_tasks() > 0 || mgr.numActiveWorkers() > 0)
    {
        mgr.manage();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        auto cut = getUpTimeMilliseconds();
        // не позволяем неджеру работать больше 1с
        if ((cut - sut) > 1000)
            break;
    }

    OFLOG_INFO(testLogger, "SUM = " << (int) sum << ", CHECKSUM = " << (int) checksum);
    NSCHECK((int) sum == (int) checksum);
    NSCHECK(mgr.numActiveWorkers() == 0);

    mgr.freeAllWorkers();
    NSCHECK(mgr.numOfWorkers() == 0);

    return 0;
}
