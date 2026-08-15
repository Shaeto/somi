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
