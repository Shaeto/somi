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

#ifndef NSSOMI_DATA_INC_PROCESSOR_H
#define NSSOMI_DATA_INC_PROCESSOR_H

#include <dcmtk/ofstd/ofcond.h>

#include <somi/logfactory.h>

#include <somi/parallel/worker.h>

#include <list>
#include <map>

class SomiDataProcessorTask : public SomiLogger
{
public:
    SomiDataProcessorTask();

    ~SomiDataProcessorTask() override;

    // returns task execution schedule time
    virtual uint64_t getExecTime() const;

    virtual const std::string& getTaskUID() const;

    virtual bool execute() = 0;

protected:
    uint64_t m_exec_time;
    std::string m_task_uid;
};

class SomiDataProcessor : public somi::parallel::activemanager, public SomiLogger
{
public:
    SomiDataProcessor(unsigned int max_workers);

    ~SomiDataProcessor() override;

    void taskCompleteStudy(
        const std::string& storageName, const std::string& studyUID, const std::string& accnum, int eventType);
    void taskRemoveFromWorklist(const std::string& storageName, const std::string& studyUID, const std::string& accnum);
    void taskRemoveFromStudylist(const std::string& requestor, const std::string& storageName, const std::string& studyUID);
    void taskUpdateStudy(const std::string& params, const std::string& recipient, const std::string& subject);

protected:
    bool addTask(SomiDataProcessorTask* task);

private:
    std::map<std::string, std::unique_ptr<SomiDataProcessorTask>> m_tasks;

    void workBegin() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t worker_id) override final;

    void workDone() override final;
};

#endif
