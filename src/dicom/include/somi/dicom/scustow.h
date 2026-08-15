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

#ifndef NSSOMI_DICOM_WEB_STOW_H
#define NSSOMI_DICOM_WEB_STOW_H

#include <somi/dicom/scuweb.h>

namespace somi
{
namespace dicom
{

class scustow : public scuweb
{
public:
    scustow(const SomiLogger& logger, scu_context&& ctx);

    virtual ~scustow();

    void close() override;

    OFCondition storeFile(const std::string& fname,
        uint64_t* pFileSize = nullptr,
        T_DIMSE_DetectedCancelParameters* cancelParameters = nullptr) override;

    OFCondition store(DcmDataset* dataSet,
        uint64_t fileSize,
        E_TransferSyntax ixfer,
        T_DIMSE_DetectedCancelParameters* cancelParameters) override;

    OFCondition echo() override;

    bool progressReport(
        int stage, int nBytesTotal, int nBytesDone, const std::string& sReport);  // stop sending if returns False

    size_t curlReadCallbackFunc(void* dest, size_t size, size_t nmemb, void* userp);

protected:
    std::string getHttpUrl();
    OFCondition insertStowData(DcmDataset* dataSet);
    std::string getErrorInfo(Json::Value& info);
    bool checkResponse(const std::string& sResponse);
    bool checkResponseXML(const std::string& sResponse, bool bFullCheck);

    std::string m_sFilePath;
};

}
}
#endif  // NSSOMI_DICOM_WEB_SCU_H