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