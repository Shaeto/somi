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