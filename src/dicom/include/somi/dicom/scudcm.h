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

#ifndef NSSOMI_DICOM_SCUDCM_H
#define NSSOMI_DICOM_SCUDCM_H

#include <somi/dicom/scu.h>
#include <somi/net/tcp/connection.h>
#include <somi/net/profile.h>

namespace somi
{

namespace dicom
{

class scudcm : public scu
{
public:
    scudcm(const SomiLogger& logger, scu_context&& ctx);

    ~scudcm(void) override;

    static void initFSM();

    // создание подключения с удалённым DICOM NET TCP устройством
    OFCondition open(const somi::net::Address& callingAddress,
        const somi::net::Address& calledAddress,
        unsigned int connectTimeout,
        unsigned int transferTimeout,
        bool acceptor,
        unsigned int pduSize,
        std::optional<unsigned long> idx_local_device,
        std::optional<unsigned long> idx_remote_device);

    // создание подключения с удалённым DICOM NET TLS устройством
    // используя данные из профиля безопасности
    OFCondition open(const somi::net::Address& callingAddress,
        const somi::net::Address& calledAddress,
        somi::net::TLSConnectionProfile& profile,
        unsigned int connectTimeout,
        unsigned int transferTimeout,
        bool acceptor,
        unsigned int pduSize,
        std::optional<unsigned long> idx_local_device,
        std::optional<unsigned long> idx_remote_device);

    // создание подключения с удалённым DICOM NET TLS устройством
    // с помощью готового транспортного уровня
    OFCondition open(const somi::net::Address& callingAddress,
        const somi::net::Address& calledAddress,
        std::shared_ptr<somi::net::Layer>& transportLayer,
        unsigned int connectTimeout,
        unsigned int transferTimeout,
        bool acceptor,
        unsigned int pduSize,
        std::optional<unsigned long> idx_local_device,
        std::optional<unsigned long> idx_remote_device);

    // использование готового подключения с удалённым DICOM NET устройством
    OFCondition open(std::unique_ptr<somi::net::Connection> conn,
        const somi::net::Address& callingAddress,
        const somi::net::Address& calledAddress,
        bool acceptor,
        unsigned int pduSize,
        std::optional<unsigned long> idx_local_device,
        std::optional<unsigned long> idx_remote_device);

    OFCondition open(T_ASC_Association* assoc, bool acceptor);

    void close() override;

    OFCondition createAssociation() override final;
    OFCondition requestAssociation() override final;
    OFCondition releaseAssociation(bool abortAssoc) override final;

    OFCondition addCommitContext() override final;
    OFCondition addMPPSContext() override final;

    OFCondition echo() override;

    OFCondition moveStudy(const std::string& StudyInstanceUID,
        const std::string& moveDestAE,
        SomiDcmMoveSCUCallback* callback = NULL) override final;

    OFCondition movePatient(
        const std::string& patientID, const std::string& moveDestAE, SomiDcmMoveSCUCallback* callback = nullptr) override final;

    OFCondition getStudy(const std::string& StudyInstanceUID, SomiDcmGetSCUCallback* callback = nullptr) override final;

    OFCondition findSCU(DcmDataset& dset,
        const std::string& abstractSyntax,
        T_DIMSE_Priority priority,
        unsigned int cancelAfterNResponses,
        std::list<std::string>* overrideKeys,
        SomiDcmFindSCUCallback* callback = nullptr) override final;

    OFCondition moveSCU(DIC_US moveMsgID,
        DcmDataset& query,
        const std::string& abstractSyntax,
        T_DIMSE_Priority priority,
        const std::string& moveDestination,
        SomiDcmMoveSCUCallback* callback = nullptr) override final;

    OFCondition getSCU(DcmDataset& query,
        const std::string& abstractSyntax,
        T_DIMSE_Priority priority,
        SomiDcmGetSCUCallback* callback = nullptr) override final;

    using scu::store;

    OFCondition store(DcmDataset& dataSet,
        uint64_t fileSize,
        E_TransferSyntax ixfer = EXS_Unknown,
        T_DIMSE_DetectedCancelParameters* cancelParameters = nullptr) override final;

    // copy presentation context from another association
    OFCondition addPresentationContext(T_ASC_Parameters* params);

    OFCondition addPresentationContext(const std::string& sopClass,
        const std::list<std::string>& sopTransferSyntaxes,
        bool combineSyntaxes = false) override final;

    OFCondition createPresentationContexts(const somi::net::DicomSession& session,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
        T_ASC_SC_ROLE proposedRole = ASC_SC_ROLE_DEFAULT,
        bool skipUnknownSOPClasses = true) override final;

    bool areSOPClassesAccepted(const std::unordered_map<std::string, int>& pSOPClasses) const override final;

    bool hasRequestedPresentationContext(const std::string& SOPClassUID) override final;

    T_ASC_PresentationContextID findAcceptedPresentationContextID(
        const std::string& abstractSyntax, const char* transferSyntax = nullptr) const override final;

    OFCondition findAcceptedTransferSyntaxes(const std::string& abstractSyntax,
        const std::string& prefXferSyntax,
        std::vector<std::pair<T_ASC_PresentationContextID, std::string>>& resXferSyntaxes) const override final;

    T_ASC_PresentationContextID findRequestedPresentationContextID(
        const std::string& abstractSyntax, const char* transferSyntax = nullptr) const override final;

    OFCondition commitSCU(bool asyncMode,
        const std::string& transUID,
        somi::list& objs,
        somi::list& successed,
        somi::list& failed) override final;

    OFCondition commitSCU(bool asyncMode,
        DcmDataset* rqDataset,
        std::function<void(const T_DIMSE_N_ActionRSP& response, DcmDataset* rspDataset, DcmDataset* statusDetail)>
            nactionRSPHandler,
        std::function<void(const T_DIMSE_N_EventReportRQ& request, DcmDataset* rqDataset, DcmDataset* statusDetail)>
            nreportRQHandler) override final;

    OFCondition createMPPS(std::string& uid,
        std::string& ppsId,
        const std::string& perfomedAE,
        const std::string& ppsStatus,
        DcmDataset& srcDSet) override final;
    OFCondition updateMPPS(const std::string& uid, const std::string& ppsStatus, DcmDataset& srcDSet) override final;

    OFCondition nreportSCU(const std::string& SOPClassUID,
        const std::string& SOPInstanceUID,
        DIC_US EventTypeID,
        DcmDataset* rqDataset,
        DIC_US& DimseStatus) override final;

    OFCondition nactionSCU(const std::string& SOPClassUID,
        const std::string& SOPInstanceUID,
        DIC_US actionTypeID,
        DcmDataset* reqDataset,
        DIC_US& DimseStatus) override final;

    // UPS (Unified Procedure Step Service, see PS 3.3 7.11 and PS 3.4 CC)
    OFCondition createUPS(std::string& uid, DcmDataset& workitem) override final;
    OFCondition updateUPS(const std::string& uid, DcmDataset& items) override final;
    OFCondition getUPS(const std::string& uid, DcmDataset& result) override final;
    OFCondition deleteUPS(const std::string& uid) override final;

    // virtual bool getPeerStatistics(uint64_t *bytesReceived, uint64_t *bytesSent);

    OFCondition sendNRequest(T_ASC_PresentationContextID presId,
        T_DIMSE_Message& request,
        DcmDataset* rqDataSet,
        T_DIMSE_Message& response,
        DcmDataset*& statusDetail,
        DcmDataset*& rspDataset,
        SomiDcmNEventReportCallback* eventHandler = nullptr) override final;

    bool getPeerStatistics(uint64_t* bytesReceived, uint64_t* bytesSent) override final;

    void setMoveOriginatorApplicationEntityTitle(const std::string& value) override
    {
        m_strMoveOriginatorAE = value;
        m_bHasMoveOriginatorAE = !m_strMoveOriginatorAE.empty();
    }

    void setMoveOriginatorID(DIC_US value) override
    {
        m_nMoveOriginatorID = value;
        m_bHasMoveOriginatorID = true;
    }

    unsigned int getTheirMaxPDUReceiveSize() const override;

    std::string getTheirImplementationVersionName() const override;

    std::string getTheirImplementationClassUID() const override;

    std::string getApplicationContextName() const override;

    std::string getRespondingAPTitle() const override;

protected:
private:
    bool m_bIsAcceptor;
    T_ASC_Network* m_net;
    T_ASC_Association* m_assoc;
    T_ASC_Parameters* m_params;
    unsigned int m_maxReceivePDULength;
    T_ASC_PresentationContextID m_context_pid;
    bool m_bCanReleaseAssociation;

    bool m_bHasMoveOriginatorAE;
    bool m_bHasMoveOriginatorID;
    std::string m_strMoveOriginatorAE;
    DIC_US m_nMoveOriginatorID;
};

}
}
#endif  // NSSOMI_DICOM_SCUDCM_H