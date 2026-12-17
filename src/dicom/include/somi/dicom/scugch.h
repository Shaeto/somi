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

#ifndef NSSOMI_DICOM_WEB_GCH_H
#define NSSOMI_DICOM_WEB_GCH_H

#include <somi/dicom/scuweb.h>

namespace somi
{
namespace dicom
{

class scugch : public scuweb
{
public:
    scugch(const SomiLogger& logger, scu_context&& ctx);

    virtual ~scugch(void);

    void close() override;

    OFCondition storeFile(const std::string& fname,
        uint64_t* pFileSize = nullptr,
        T_DIMSE_DetectedCancelParameters* cancelParameters = nullptr) override;

    OFCondition store(DcmDataset* dataSet,
        uint64_t fileSize,
        E_TransferSyntax ixfer = EXS_Unknown,
        T_DIMSE_DetectedCancelParameters* cancelParameters = nullptr) override;

    OFCondition echo() override;

    OFCondition findSCU(DcmDataset& dset,
        const std::string& abstractSyntax,
        T_DIMSE_Priority priority,
        unsigned int cancelAfterNResponses,
        std::list<std::string>* overrideKeys,
        SomiDcmFindSCUCallback* callback = nullptr) override;

    OFCondition getSCU(DcmDataset* query,
        const std::string& abstractSyntax,
        T_DIMSE_Priority priority,
        SomiDcmGetSCUCallback* callback = nullptr) override;

    OFCondition list(const std::string& sBucketName, int cancelAfterNResponses, SomiDcmWebListCallback* callback = nullptr);

protected:
    bool createDataSet();
    bool createDICOMStore(const std::string& sStore);
    bool insertData(const std::string& sStore, DcmDataset* dataSet, bool bPreProc);
    std::string getErrorInfo(Json::Value& info);
    bool checkResponse(const std::string& sResponse);
    bool checkResponseXML(const std::string& sResponse);
    void createDatasetPath(std::string& sDataset) const;
    bool isDatasetAvailable(const std::string& sDataset);
    bool isDICOMStoreAvailable(const std::string& sStore);
    std::string getAlias(std::string& sName);

    std::string m_Location;
    std::string m_Dataset;
    std::string m_sFilePath;
};

}
}
#endif  // NSSOMI_DICOM_WEB_GCH_H