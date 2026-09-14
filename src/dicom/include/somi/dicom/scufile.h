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

#ifndef NSSOMI_DCMSCU_FILE_H
#define NSSOMI_DCMSCU_FILE_H

#include <somi/dicom/scu.h>
#include <somi/dicom/datastorage.h>
#include <somi/dicom/file_container.h>
#include <somi/dicom/archive.h>

#include <memory>

namespace somi
{

namespace dicom
{

class scufile : public scu
{
public:
    // enum class ContainerType { Unknown, FileSystem, ZipFile };
    // enum class StorageType { Unknown, FileSystem };
    scufile(const SomiLogger& logger, scu_context&& ctx);

    ~scufile(void) override;

    OFCondition open(const somi::net::Address& callingAddress,
        const somi::net::Address& calledAddress,
        std::optional<unsigned int> idx_local_device,
        std::optional<unsigned int> idx_remote_device);

    using scu::store;

    OFCondition store(DcmDataset& dataSet,
        uint64_t fileSize,
        E_TransferSyntax ixfer,
        T_DIMSE_DetectedCancelParameters* cancelParameters) override;

    OFCondition transferInit(void) override;

    OFCondition transferEnd(void) override;

    void close() override;

    bool getPeerStatistics(uint64_t* bytesReceived, uint64_t* bytesSent) override;

private:
    std::shared_ptr<SomiArchive> m_archive;
    bool m_need_open_archive;

    OFCondition getUid(DcmDataset* dataSet, std::string& uid);
    bool getAccessCredentials(std::string& access_key_id, std::string& secret_access_key);
};

}
}
#endif