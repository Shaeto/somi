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

#ifndef NSSOMI_DICOM_REQUEST_HANDLER_H
#define NSSOMI_DICOM_REQUEST_HANDLER_H

#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/assoc.h>

#include <somi/parallel/worker.h>
#include <somi/net/session.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/utils/list.h>
#include <somi/incoming.h>

#include <somi/properties/aeaclentry.h>
#include <somi/properties/aelocalentry.h>
#include <somi/properties/aeremoteentry.h>

#include <optional>

class DcmQueryRetrieveDatabaseHandle;

#define REQUEST_HANDLER_WORKER_TIME_LIMIT 60 * 60

/// enumeration describing reasons for refusing an association request
enum DE_RefuseReason
{
    /// too many concurrent associations
    DE_TooManyAssociations,
    /// forced by service settings
    DE_Forced,
    /// called service is disabled
    DE_Disabled,
    /// fork system function failed
    DE_CannotFork,
    /// bad application context (not DICOM)
    DE_BadAppContext,
    /// called AE title not recognized (access not authorised)
    DE_CalledAETitleNotRecognized,
    /// calling AE title not recognized (access not authorised)
    DE_CallingAeTitleNotRecognized,
    /// no implementation class UID provided
    DE_NoImplementationClassUid,
    /// no acceptable presentation contexts
    DE_NoAcceptableContexts,
    /// internal error
    DE_InternalError,
    /// other non-specific reason
    DE_NoReason
};

namespace somi
{

namespace dicom
{

// request handler parameters
class RequestHandlerWorkerParams
{
public:
    RequestHandlerWorkerParams(const somi::net::DicomSession& session, std::unique_ptr<somi::net::Connection> con)
    : m_con(std::move(con))
    , m_session(session)
    {
    }

    ~RequestHandlerWorkerParams()
    {
    }

protected:
    friend class RequestHandler;

    std::unique_ptr<somi::net::Connection> m_con;
    somi::net::DicomSession m_session;
};

class RequestHandlerWorker : public somi::parallel::worker, public SomiLogger
{
public:
    RequestHandlerWorker(uint64_t worker_id);

    ~RequestHandlerWorker() override;

    OFCondition open(const somi::net::DicomSession& session, std::unique_ptr<somi::net::Connection> con);

    uint64_t getCID() const
    {
        return m_cid;
    }

protected:
    uint64_t m_cid = 0;
    T_ASC_Network* m_net;
    T_ASC_Association* m_assoc;

    somi::net::DicomSession m_session;

    OFCondition negotiateAssociation();
    OFCondition refuseAssociation(T_ASC_Association** assoc, DE_RefuseReason reason);
    void refuseAnyStorageContexts();
    bool hasAnyStorageContexts() const;

    OFCondition dispatch(DcmQueryRetrieveDatabaseHandle& db, bool correctUIDPadding);
    OFCondition handleAssociation(DcmQueryRetrieveDatabaseHandle& db, bool correctUIDPadding);
    OFCondition echoSCP(const DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_C_EchoRQ* req, T_ASC_PresentationContextID presID);
    OFCondition storeSCP(DcmQueryRetrieveDatabaseHandle& db,
        T_DIMSE_C_StoreRQ* req,
        T_ASC_PresentationContextID presID,
        bool correctUIDPadding,
        std::set<std::string>* studiesUIDs = nullptr);
    OFCondition findSCP(DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_C_FindRQ* request, T_ASC_PresentationContextID presID);
    OFCondition moveSCP(DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_C_MoveRQ* request, T_ASC_PresentationContextID presID);
    OFCondition getSCP(DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_C_GetRQ* request, T_ASC_PresentationContextID presID);

    OFCondition ngetSCP(DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID);
    OFCondition nsetSCP(DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID);
    OFCondition nreportSCP(const DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID);
    OFCondition nactionSCP(DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID);
    OFCondition ncreateSCP(DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID);
    OFCondition ndeleteSCP(DcmQueryRetrieveDatabaseHandle& db, T_DIMSE_Message& rq, T_ASC_PresentationContextID presID);

    // MPPS
    OFCondition mppsNCreate(const DcmQueryRetrieveDatabaseHandle& db,
        const std::string& SOPInstanceUID,
        const T_DIMSE_N_CreateRQ& rq,
        const DcmDataset& rqDataset,
        T_DIMSE_N_CreateRSP& rsp,
        DcmDataset*& rspDataset);

    OFCondition mppsNSet(const DcmQueryRetrieveDatabaseHandle& db,
        const std::string& SOPInstanceUID,
        const T_DIMSE_N_SetRQ& rq,
        const DcmDataset& rqDataset,
        T_DIMSE_N_SetRSP& rsp,
        DcmDataset*& rspDataset);

    OFCondition mppsNDelete(const DcmQueryRetrieveDatabaseHandle& db,
        const std::string& SOPInstanceUID,
        const T_DIMSE_N_DeleteRQ& rq,
        T_DIMSE_N_DeleteRSP& rsp);

    // UPS
    OFCondition upsNCreate(DcmQueryRetrieveDatabaseHandle& db, const std::string& SOPInstanceUID, DcmDataset& rqDataset);
    OFCondition upsNSet(DcmQueryRetrieveDatabaseHandle& db, const std::string& SOPInstanceUID, DcmDataset& rqDataset);
    OFCondition upsNGet(DcmQueryRetrieveDatabaseHandle& db, const std::string& SOPInstanceUID, DcmDataset& rspDataset);
    OFCondition upsNDelete(DcmQueryRetrieveDatabaseHandle& db, const std::string& SOPInstanceUID);

    bool acceptUnknownSOPClasses() const;

    void dumpNMessage(T_DIMSE_Message& msg, DcmItem* dataset, bool outgoing);


private:
    unsigned int m_timeout;

    bool m_refuseAssociation;
    bool m_rejectWithoutImplementationUID;

    /// calling device settings (copy from AeRemoteEntry)
    bool m_aeRemoteEnabled;
    bool m_aeRemoteAcceptUnknownSOPClasses;
    somi::net::Address m_aeRemoteAddress;
    std::optional<unsigned long> m_aeRemoteIndex;
    enum_somiLogLevel m_aeRemoteLogLevel;
    std::string m_aeRemoteSupportedCharacterSet;
    unsigned int m_aeRemoteTimeout;
    bool m_aeRemoteIgnoreCStoreData;

    void capture_aeRemoteFields(unsigned long index, const somi::props::AeRemoteEntry& entry);

    /// called device settings (copy from AeLocalEntry)
    bool m_aeLocalEnabled;
    bool m_aeLocalAcceptUnknownSOPClasses;
    somi::net::Address m_aeLocalAddress;
    int m_aeLocalCompleteStudyMode;
    std::optional<unsigned long> m_aeLocalIndex;
    enum_somiLogLevel m_aeLocalLogLevel;
    somi::props::AeLocalEntry::RegisterUnknownModalities m_aeLocalRegisterUnknownModalities;
    somi::props::AeLocalEntry::StorageCommitMode m_aeLocalStorageCommitMode;
    std::string m_aeLocalStorageName;
    std::string m_aeLocalSupportedCharacterSet;
    std::string m_aeLocalWorklistScheduledStationAETitle;
    unsigned int m_aeLocalTimeout;

    void capture_aeLocalFields(unsigned long index, const somi::props::AeLocalEntry& entry);

    /// acl settings (copy from AeACLEntry)
    std::optional<unsigned long> m_aeclIndex;
    somi::props::AeACLEntry::AccessMode m_aeclAccessMode;

    void capture_aeACLFields(unsigned long index, const somi::props::AeACLEntry& entry);

    void run() override final;

    void closeNetwork(void);

    // some statistics
    unsigned int m_nGoodCEchoRequests;
    unsigned int m_nBadCEchoRequests;

    unsigned int m_nGoodCStoreRequests;
    unsigned int m_nBadCStoreRequests;

    unsigned int m_nGoodCFindRequests;
    unsigned int m_nBadCFindRequests;

    unsigned int m_nGoodCMoveRequests;
    unsigned int m_nBadCMoveRequests;

    unsigned int m_nImagesReceived;
    unsigned int m_nStudiesReceived;
    unsigned int m_nImagesDuplicatesReceived;

    // ссылка на запись состояния обработчика запроса
    somi::incoming::CallEntry m_aeicProgressStatus;
};

class RequestHandler : public somi::parallel::activemanager, public SomiLogger
{
public:
    RequestHandler(unsigned int max_workers, unsigned int max_connections);

    ~RequestHandler() override;

    bool processRequest(std::unique_ptr<RequestHandlerWorkerParams> params);

    bool cancelRequest(uint64_t cid);

private:
    time_t m_time_check_slow_workers;

    std::list<std::unique_ptr<RequestHandlerWorkerParams>> m_incomings;

    size_t m_limit;

    // cppcheck-suppress unusedPrivateFunction
    void dumpQueue();

    void manage() override final;

    std::unique_ptr<somi::worker> makeNextWorker(somi::worker::worker_id_t id) override final;
};

}
}
#endif
