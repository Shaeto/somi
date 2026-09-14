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