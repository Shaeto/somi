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

#ifndef NSSOMI_DICOMDIRMANAGER_H
#define NSSOMI_DICOMDIRMANAGER_H

#include <somi/logfactory.h>
#include <somi/dicom/error.h>
#include <somi/dicom/file_container.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcddirif.h>
#include <dcmtk/ofstd/ofcond.h>
#include <string>
#include <vector>
#include <memory>

class DcmDataset;
class SomiContainer;

/// @brief Dicomdir manager.
class SomiDicomDirManager : SomiLogger
{
public:
    SomiDicomDirManager(const SomiLogger& logger, const std::string& workPath, std::shared_ptr<SomiContainer> container);

    ~SomiDicomDirManager() override;

    SomiDicomDirManager(const SomiDicomDirManager&) = delete;
    SomiDicomDirManager& operator=(const SomiDicomDirManager&) = delete;
    /**
     * @brief Load the DICOMDIR file from Container.
     * @param doc_path Path to the document related to the container.
     * @param app_profile Application profile (for DICOMDIR).
     * @return OFCondition object.
     */
    OFCondition loadDicomdir(const std::string& doc_path, const std::string& app_profile);

    /**
     * @brief Add a file to DICOMDIR.
     * @param study Study.
     * @param target_file Target file in the container, including a local path.
     */
    OFCondition addFileToDicomdir(DcmDataset* dataset, const std::string& target_file);

    /**
     * @brief Save the DICOMDIR file to Container.
     */
    OFCondition saveDicomdir();

    /**
     * @brief Get the DICOMDIR file path.
     */
    static const std::string& getDicomDataInternalPath();

private:
    const std::string m_workPath;
    DicomDirInterface m_ddif;
    std::shared_ptr<SomiContainer> m_container;
    std::string m_dicomdir_path, m_doc_path;

    OFCondition newDicomdir(const std::string& doc_path, const std::string& app_profile);
    OFCondition generateTmpDicomdirPath();
    OFCondition removeTmpDicomdirPath();
};

#endif