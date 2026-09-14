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