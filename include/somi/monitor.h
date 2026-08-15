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

#ifndef NSSOMI_DICOM_HOST_MONITOR_H
#define NSSOMI_DICOM_HOST_MONITOR_H

#include <map>

#include <somi/parallel/worker.h>
#include <somi/logfactory.h>

#include <somi/remoteaes.h>
#include <somi/dicom/scu.h>

namespace somi
{

namespace dicom
{

class HostMonitorWorker : public somi::parallel::worker, public SomiLogger
{
public:
    HostMonitorWorker(uint64_t worker_id);
    ~HostMonitorWorker() override;

    bool open(SomiAeRemoteManager::index_type id, std::string myAE);

    SomiAeRemoteManager::index_type getID() const
    {
        return m_id;
    }

    bool getStatus() const
    {
        return m_echo_status;
    }

protected:
private:
    SomiAeRemoteManager::index_type m_id;
    std::unique_ptr<somi::dicom::scu> m_scu;
    bool m_echo_status;
    unsigned int m_numPresentationCtx;
    unsigned int m_numXferSyntaxes;

    void run() override final;
};

class HostMonitor : public somi::parallel::activemanager, public SomiLogger
{
public:
    HostMonitor(unsigned int max_workers);

    ~HostMonitor() override;

private:
    std::string m_myAE;

    // время следующего порождения новых задач мониторинга
    uint64_t m_update_interval;

    // параметры задачи мониторинга
    struct Task
    {
        // можно запустить ?
        bool runnable;
        // интервал между запусками
        unsigned int runInterval;
        // время следующего запуска задачи
        uint64_t nextRunTime;
    };

    // список задач мониторинга составленный на основе свойств записей
    // таблицы удалённых устройств
    std::map<SomiAeRemoteManager::index_type, Task> m_tasks;

    void doMonitoring(int timeDelta);

    void workBegin() override final;

    void manage() override final;

    void workDone() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t) override final;
};

}
}
#endif