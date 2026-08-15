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

#ifndef NSSOMI_STUDY_COMPRESSOR_H
#define NSSOMI_STUDY_COMPRESSOR_H

#include <somi/logfactory.h>
#include <somi/parallel/worker.h>

#include <list>
#include <map>

class SomiStudyCompressorTask
{
public:
    SomiStudyCompressorTask(const std::string& storageName, const std::string& studyUid, const std::string& compressionUID);

    virtual ~SomiStudyCompressorTask(){};

    virtual const std::string& getTaskUID() const;

    const std::string& getStorageName() const
    {
        return m_storageName;
    }
    const std::string& getStudyUid() const
    {
        return m_studyUid;
    }
    const std::string& getCompressionUid() const
    {
        return m_compressionUid;
    }

protected:
    std::string m_task_uid;

private:
    std::string m_storageName;
    std::string m_studyUid;
    std::string m_compressionUid;
};

class SomiStudyCompressor : public somi::parallel::activemanager, public SomiLogger
{
public:
    SomiStudyCompressor(unsigned int max_workers);
    ~SomiStudyCompressor() override;

    void compressStudy(const std::string& storageName, const std::string& studyUID, const std::string& compressionUID);

protected:
    bool addTask(std::unique_ptr<SomiStudyCompressorTask> task);

private:
    std::map<std::string, std::unique_ptr<SomiStudyCompressorTask>> m_tasks;

    void workBegin() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t) override final;
};

#endif