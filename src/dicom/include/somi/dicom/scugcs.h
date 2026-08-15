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

#ifndef NSSOMI_DICOM_WEB_GCS_H
#define NSSOMI_DICOM_WEB_GCS_H

#include <somi/dicom/scuweb.h>

namespace somi
{
namespace dicom
{

class scugcs : public scuweb
{
public:
    scugcs(const SomiLogger& logger, scu_context&& ctx);

    virtual ~scugcs();

    void close() override;

    OFCondition storeFile(const std::string& fname,
        uint64_t* pFileSize = nullptr,
        T_DIMSE_DetectedCancelParameters* cancelParameters = nullptr) override;

    OFCondition store(DcmFileFormat* dfile,
        uint64_t fileSize,
        E_TransferSyntax ixfer = EXS_Unknown,
        T_DIMSE_DetectedCancelParameters* cancelParameters = nullptr) override;

    OFCondition echo() override;

    OFCondition findSCU(DcmDataset& dset,
        const std::string& abstractSyntax,
        T_DIMSE_Priority priority,
        int cancelAfterNResponses,
        std::list<std::string>* overrideKeys,
        SomiDcmFindSCUCallback* callback = nullptr) override;

    OFCondition getSCU(DcmDataset* query,
        const std::string& abstractSyntax,
        T_DIMSE_Priority priority,
        SomiDcmGetSCUCallback* callback = nullptr) override;

    OFCondition list(const std::string& sBucketName, int cancelAfterNResponses, SomiDcmWebListCallback* callback = nullptr);

protected:
    bool checkResponse(const std::string& sResponse);
    std::string m_sFilePath;

private:
    size_t curlReadCallbackFunc(void* dest, size_t size, size_t nmemb, void* userp);
    bool getFileName(const std::string& sPath, std::string& sName, DcmDataset* dataSet);
};

}
}
#endif  // NSSOMI_DICOM_WEB_GCS_H