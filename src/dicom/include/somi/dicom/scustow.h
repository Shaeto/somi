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