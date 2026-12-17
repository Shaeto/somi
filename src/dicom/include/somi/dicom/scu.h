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

#ifndef NSSOMI_DICOM_SCU_H
#define NSSOMI_DICOM_SCU_H

#include <optional>
#include <functional>

#include <dcmtk/config/osconfig.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/dimse.h>

#include <somi/interface/syntaxes.h>
#include <somi/interface/automation.h>
#include <somi/interface/statistics.h>
#include <somi/interface/logger.h>
#include <somi/interface/scripting.h>

#include <somi/utils/list.h>

#include <somi/net/connection.h>
#include <somi/net/address.h>
#include <somi/net/session.h>

#include <somi/logfactory.h>

class DcmFileFormat;
class SomiDcmNEventReportCallback;

namespace somi
{
namespace dsi
{
class node;
}
}

// forward declarations of classes and structs
class DcmDataset;
struct T_ASC_Association;
struct T_ASC_Parameters;
struct T_DIMSE_C_FindRQ;
struct T_DIMSE_C_FindRSP;

/** Abstract base class for Find SCU callbacks. During a C-FIND operation, the
 *  callback() method of a callback handler object derived from this class is
 *  called once for each incoming C-FIND-RSP message. The callback method has
 *  access to the original C-FIND-RQ message (but not the request dataset), the
 *  current C-FIND-RSP message including its dataset, the number of the current
 *  request, the association over which the request is received and the
 *  presentation context ID. The callback is needed to process the incoming
 *  message (e.g., display on screen, add to some list, store to file). The
 *  callback may also issue a C-FIND-CANCEL message if needed. Implementations
 *  may provide their own callbacks, which must be derived from this base
 *  class.
 */
class SomiDcmFindSCUCallback
{
public:
    /// default constructor
    SomiDcmFindSCUCallback();

    /// destructor
    virtual ~SomiDcmFindSCUCallback()
    {
    }

    /** callback method that is called once for each incoming C-FIND-RSP message.
     *  @param request DIMSE command of the original C-FIND request
     *  @param responseCount number of current response
     *  @param rsp DIMSE command of incoming C-FIND response
     *  @param responseIdentifiers dataset of incoming C-FIND response
     */
    virtual void callback(T_DIMSE_C_FindRQ* request, int responseCount, T_DIMSE_C_FindRSP* rsp, DcmDataset* responseIdentifiers)
        = 0;

    /** assigns a value to member variable assoc_. Used by FindSCU code
     *  (class DcmFindSCU) to store a pointer to the current association
     *  before the callback object is used.
     *  @param assoc pointer to current association
     */
    void setAssociation(T_ASC_Association* assoc);

    /** assigns a value to member variable presId_. Used by FindSCU code
     *  (class scu) to store the current presentation context ID
     *  before the callback object is used.
     *  @param presId current presentation context ID
     */
    void setPresentationContextID(T_ASC_PresentationContextID presId);

protected: /* the two member variables are protected and can be accessed from derived classes */
    /// pointer to current association. Will contain valid value when callback() is called.
    T_ASC_Association* assoc_;

    /// current presentation context ID. Will contain valid value when callback() is called.
    T_ASC_PresentationContextID presId_;
};

/** Abstract base class for Move SCU callbacks. During a C-MOVE operation, the
 *  callback() method of a callback handler object derived from this class is
 *  called once for each incoming C-MOVE-RSP message. The callback method has
 *  access to the original C-MOVE-RQ message (but not the request dataset), the
 *  current C-MOVE-RSP message including its dataset, the number of the current
 *  request, the association over which the request is received and the
 *  presentation context ID. The callback is needed to process the incoming
 *  message (e.g., display on screen, add to some list, store to file). The
 *  callback may also issue a C-MOVE-CANCEL message if needed. Implementations
 *  may provide their own callbacks, which must be derived from this base
 *  class.
 */
class SomiDcmMoveSCUCallback
{
public:
    /// default constructor
    SomiDcmMoveSCUCallback();

    /// destructor
    virtual ~SomiDcmMoveSCUCallback()
    {
    }

    /** callback method that is called once for each incoming C-MOVE-RSP message.
     *  @param request DIMSE command of the original C-MOVE request
     *  @param responseCount number of current response
     *  @param rsp DIMSE command of incoming C-MOVE response
     *  @param responseIdentifiers dataset of incoming C-MOVE response
     */
    virtual void callback(T_DIMSE_C_MoveRQ* request, int responseCount, T_DIMSE_C_MoveRSP* rsp) = 0;

    virtual void callbackSubOp(T_ASC_Network* aNet, T_ASC_Association** subAssoc) = 0;

    /** assigns a value to member variable assoc_. Used by MOVESCU code
     *  (class DcmMOVESCU) to store a pointer to the current association
     *  before the callback object is used.
     *  @param assoc pointer to current association
     */
    void setAssociation(T_ASC_Association* assoc);

    /** assigns a value to member variable presId_. Used by MOVESCU code
     *  (class scu) to store the current presentation context ID
     *  before the callback object is used.
     *  @param presId current presentation context ID
     */
    void setPresentationContextID(T_ASC_PresentationContextID presId);

    int getNumFailedResponses() const;

protected: /* the two member variables are protected and can be accessed from derived classes */
    /// pointer to current association. Will contain valid value when callback() is called.
    T_ASC_Association* assoc_;

    /// current presentation context ID. Will contain valid value when callback() is called.
    T_ASC_PresentationContextID presId_;

    /// number of C-Move responses with bad status
    int m_numFailedResponses;
};

/** Abstract base class for Get SCU callbacks. During a C-GET operation, the
 *  callback() method of a callback handler object derived from this class is
 *  called once for each incoming C-GET-RSP message. The callback method has
 *  access to the original C-GET-RQ message (but not the request dataset), the
 *  current C-GET-RSP message including its dataset, the number of the current
 *  request, the association over which the request is received and the
 *  presentation context ID. The callback is needed to process the incoming
 *  message (e.g., display on screen, add to some list, store to file). The
 *  callback may also issue a C-GET-CANCEL message if needed. Implementations
 *  may provide their own callbacks, which must be derived from this base
 *  class.
 */
class SomiDcmGetSCUCallback
{
public:
    /// default constructor
    SomiDcmGetSCUCallback();

    /// destructor
    virtual ~SomiDcmGetSCUCallback()
    {
    }

    /** callback method that is called once for each incoming C-GET-RSP message.
     *  @param request DIMSE command of the original C-GET request
     *  @param responseCount number of current response
     *  @param rsp DIMSE command of incoming C-GET response
     *  @param responseIdentifiers dataset of incoming C-GET response
     */
    virtual void callback(T_DIMSE_C_GetRQ* request, int responseCount, T_DIMSE_C_GetRSP* rsp) = 0;

    virtual void callbackSubOp(T_ASC_Association* assoc,
        T_ASC_PresentationContextID presID,
        T_DIMSE_C_StoreRQ* request,
        T_DIMSE_BlockingMode blockMode,
        int timeout)
        = 0;

    /** callback method that is called once for each incoming data object ( file).
     *  @param pData pointer to raw data
     *  @param nSize data size
     */
    virtual void callbackData(const char* pData, size_t nSize) = 0;

    /** assigns a value to member variable assoc_. Used by GETSCU code
     *  (class DcmGETSCU) to store a pointer to the current association
     *  before the callback object is used.
     *  @param assoc pointer to current association
     */
    void setAssociation(T_ASC_Association* assoc);

    /** assigns a value to member variable presId_. Used by GETSCU code
     *  (class scu) to store the current presentation context ID
     *  before the callback object is used.
     *  @param presId current presentation context ID
     */
    void setPresentationContextID(T_ASC_PresentationContextID presId);

    void setTimeout(int timeout);

    int getNumFailedResponses() const;

protected: /* the two member variables are protected and can be accessed from derived classes */
    /// pointer to current association. Will contain valid value when callback() is called.
    T_ASC_Association* assoc_;

    /// current presentation context ID. Will contain valid value when callback() is called.
    T_ASC_PresentationContextID presId_;

    /// number of C-Get responses with bad status
    int m_numFailedResponses;

    /// DIMSE/ASC timeout in seconds
    int m_timeout;

    /// cancelled flag
    bool m_cancelled;
};

/** Default implementation of GetSCU callback class. This implementation is
 *  used when no explicit callback is passed by the user, e.g. in the findscu tool.
 */
class SomiDcmGetSCUDefaultCallback : public SomiDcmGetSCUCallback, public SomiLogger
{
public:
    /** constructor
     *  @param extractResponsesToFile if true, C-GET-RSP datasets will be stored as DICOM files
     *  @param cancelAfterNResponses if non-negative, a C-GET-CANCEL will be issued after the
     *    given number of incoming C-GET-RSP messages
     */
    SomiDcmGetSCUDefaultCallback();

    /// destructor
    ~SomiDcmGetSCUDefaultCallback() override
    {
    }

    /** callback method that is called once for each incoming C-GET-RSP message.
     *  @param request DIMSE command of the original C-GET request
     *  @param responseCount number of current response
     *  @param rsp DIMSE command of incoming C-GET response
     *  @param responseIdentifiers dataset of incoming C-GET response
     */
    void callback(T_DIMSE_C_GetRQ* request, int responseCount, T_DIMSE_C_GetRSP* rsp) override;

    void callbackSubOp(T_ASC_Association* assoc,
        T_ASC_PresentationContextID presID,
        T_DIMSE_C_StoreRQ* request,
        T_DIMSE_BlockingMode blockMode,
        int timeout) override;

    void callbackData(const char* pData, size_t nSize) override;

private:
};

/** Default implementation of FindSCU callback class. This implementation is
 *  used when no explicit callback is passed by the user, e.g. in the findscu tool.
 */
class SomiDcmFindSCUDefaultCallback : public SomiDcmFindSCUCallback, public SomiLogger
{
public:
    /** constructor
     *  @param extractResponsesToFile if true, C-FIND-RSP datasets will be stored as DICOM files
     *  @param cancelAfterNResponses if non-negative, a C-FIND-CANCEL will be issued after the
     *    given number of incoming C-FIND-RSP messages
     */
    SomiDcmFindSCUDefaultCallback(unsigned int cancelAfterNResponses);

    /// destructor
    ~SomiDcmFindSCUDefaultCallback() override
    {
    }

    /** callback method that is called once for each incoming C-FIND-RSP message.
     *  @param request DIMSE command of the original C-FIND request
     *  @param responseCount number of current response
     *  @param rsp DIMSE command of incoming C-FIND response
     *  @param responseIdentifiers dataset of incoming C-FIND response
     */
    void callback(
        T_DIMSE_C_FindRQ* request, int responseCount, T_DIMSE_C_FindRSP* rsp, DcmDataset* responseIdentifiers) override;

private:
    /// if > 0, a C-FIND-CANCEL will be issued after the given number of incoming C-FIND-RSP messages
    unsigned int cancelAfterNResponses_;
};

namespace somi
{

namespace dicom
{

struct scu_context
{
    scu_context(const std::string& workPath_,
        const somi::dicom::ISyntaxConfiguration* syntaxConfig_ = nullptr,
        somi::automation::IAutomator* automator_ = nullptr,
        somi::stats::IStatistician* statistician_ = nullptr,
        somi::log::IAccessLogger* registrar_ = nullptr,
        somi::lua::IInterpreterCreator* scripting_ = nullptr)
    : workPath(workPath_)
    , syntaxConfig(syntaxConfig_)
    , automator(automator_)
    , statistician(statistician_)
    , registrar(registrar_)
    , scripting(scripting_)
    {
    }

    const std::string& workPath;
    const somi::dicom::ISyntaxConfiguration* syntaxConfig;
    somi::automation::IAutomator* automator;
    const somi::stats::IStatistician* statistician;
    somi::log::IAccessLogger* registrar;
    somi::lua::IInterpreterCreator* scripting;
};

/// this class and its children currently are not MT safe. do not call it from different computing threads.
class scu : public SomiLogger
{
public:
    scu(const SomiLogger& logger, scu_context&& ctx);

    ~scu() override;

    static std::unique_ptr<scu> createSCU(somi::net::Scheme::Type eType, const SomiLogger& logger, scu_context&& ctx);

    virtual void close();

    void setNetworkTransferSyntax(E_TransferSyntax networkTransferSyntax);

    virtual OFCondition createAssociation();

    virtual OFCondition requestAssociation();

    virtual OFCondition releaseAssociation(bool abortAssoc);

    virtual OFCondition addCommitContext();

    virtual OFCondition addMPPSContext();

    virtual OFCondition addPresentationContext(
        const std::string& sopClass, const std::list<std::string>& sopTransferSyntaxes, bool combineSyntaxes = false);

    virtual OFCondition createPresentationContexts(const somi::net::DicomSession& session,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
        T_ASC_SC_ROLE proposedRole = ASC_SC_ROLE_DEFAULT,
        bool skipUnknownSOPClasses = true);

    virtual bool areSOPClassesAccepted(const std::unordered_map<std::string, int>& pSOPClasses) const;

    /* Tries to find a presentation context that matches the characteristics
     * of the given DICOM dataset best
     * - if possible finds a presentation context with matching TS
     * - then tries to find an explicit VR uncompressed TS presentation ctx
     * - then tries to find an implicit VR uncompressed TS presentation ctx
     * - finally accepts each matching presentation ctx independent of TS.
     * @param abstractSyntax [in] The UID of the abstract syntax (e.g.\ SOP class) to find
     * @param prefXferSyntax [in] The transfer syntax (UID) that should be preferred for the given abstract syntax name
     * @param resXferSyntaxes [out] The list of matched transfer syntaxes arranged in order of precedence,
     *                              the first element of the list has the highest priority
     * @return EC_Normal if successful, an error code otherwise.
     */
    virtual OFCondition findAcceptedTransferSyntaxes(const std::string& /*abstractSyntax*/,
        const std::string& /*prefXferSyntax*/,
        std::vector<std::pair<T_ASC_PresentationContextID, std::string>>& /*resXferSyntaxes*/) const
    {
        return EC_NotYetImplemented;
    }

    void setCorrectUIDPadding(bool value)
    {
        m_correctUIDPadding = value;
    }

    void showPresentationContexts(bool show)
    {
        m_showPresentationContexts = show;
    }

    virtual bool hasRequestedPresentationContext(const std::string& SOPClassUID);

    virtual OFCondition findSCU(DcmDataset& dset,
        const std::string& abstractSyntax,
        T_DIMSE_Priority priority,
        unsigned int cancelAfterNResponses,
        std::list<std::string>* overrideKeys,
        SomiDcmFindSCUCallback* callback = nullptr);

    virtual OFCondition moveSCU(DIC_US moveMsgID,
        DcmDataset& query,
        const std::string& abstractSyntax,
        T_DIMSE_Priority priority,
        const std::string& moveDestination,
        SomiDcmMoveSCUCallback* callback = nullptr);

    virtual OFCondition getSCU(DcmDataset& query,
        const std::string& abstractSyntax,
        T_DIMSE_Priority priority,
        SomiDcmGetSCUCallback* callback = nullptr);


    /** DICOM data transfer machinery
     */

    /** notify implementation that the (batch) transfer is starting
     * called code can prepare anything necassary and return status
     */
    virtual OFCondition transferInit(void);

    virtual OFCondition storeFile(
        const std::string& fname, uint64_t* pFileSize = NULL, T_DIMSE_DetectedCancelParameters* cancelParameters = NULL);

    virtual OFCondition store(DcmFileFormat& dfile,
        uint64_t fileSize,
        E_TransferSyntax ixfer = EXS_Unknown,
        T_DIMSE_DetectedCancelParameters* cancelParameters = NULL);

    virtual OFCondition store(DcmDataset& dataSet,
        uint64_t fileSize,
        E_TransferSyntax ixfer = EXS_Unknown,
        T_DIMSE_DetectedCancelParameters* cancelParameters = NULL);

    /** notify implementation that the transfer has completed
     *
     */
    virtual OFCondition transferEnd(void);

    virtual OFCondition moveStudy(
        const std::string& StudyInstanceUID, const std::string& moveDestAE, SomiDcmMoveSCUCallback* callback = NULL);

    virtual OFCondition movePatient(
        const std::string& PatientID, const std::string& moveDestAE, SomiDcmMoveSCUCallback* callback = NULL);

    virtual OFCondition getStudy(const std::string& StudyInstanceUID, SomiDcmGetSCUCallback* callback = NULL);

    virtual OFCondition echo();

    virtual OFCondition performQuery();

    virtual T_ASC_PresentationContextID findAcceptedPresentationContextID(
        [[maybe_unused]] const std::string& abstractSyntax, [[maybe_unused]] const char* transferSyntax = nullptr) const
    {
        return 0;
    }

    virtual T_ASC_PresentationContextID findRequestedPresentationContextID(
        [[maybe_unused]] const std::string& abstractSyntax, [[maybe_unused]] const char* transferSyntax = nullptr) const
    {
        return 0;
    }

    // send DICOM Storage Commitment request
    // in: transUID - A Transaction UID, identifying this commit request
    // in: objs - list of objects instance uids and sop classes
    // out:
    virtual OFCondition commitSCU(bool /*asyncMode*/,
        const std::string& /*transUID*/,
        somi::list& /*objs*/,
        somi::list& /*successed*/,
        somi::list& /*failed*/)
    {
        return EC_NotYetImplemented;
    }

    virtual OFCondition commitSCU(bool /*asyncMode*/,
        DcmDataset* /*rqDataset*/,
        std::function<void(const T_DIMSE_N_ActionRSP& response, DcmDataset* rspDataset, DcmDataset* statusDetail)>
        /*nactionRSPHandler*/,
        std::function<void(const T_DIMSE_N_EventReportRQ& request, DcmDataset* rqDataset, DcmDataset* statusDetail)>
        /*nreportRQHandler*/)
    {
        return EC_NotYetImplemented;
    }

    virtual OFCondition createMPPS(
        std::string& uid, std::string& ppsId, const std::string& perfomedAE, const std::string& ppsStatus, DcmDataset& srcDSet);

    virtual OFCondition updateMPPS(const std::string& uid, const std::string& ppsStatus, DcmDataset& srcDSet);

    // send DICOM N-Report request
    virtual OFCondition nreportSCU(const std::string& /*SOPClassUID*/,
        const std::string& /*SOPInstanceUID*/,
        DIC_US /*EventTypeID*/,
        DcmDataset* /*rqDataset*/,
        DIC_US& /*DimseStatus*/)
    {
        return EC_NotYetImplemented;
    }

    // send DICOM N-Action request
    virtual OFCondition nactionSCU(const std::string& /*SOPClassUID*/,
        const std::string& /*SOPInstanceUID*/,
        DIC_US /*actionTypeID*/,
        DcmDataset* /*reqDataset*/,
        DIC_US& /*DimseStatus*/)
    {
        return EC_NotYetImplemented;
    }

    // UPS (Unified Procedure Step Service, see PS 3.3 7.11 and PS 3.4 CC)

    virtual OFCondition createUPS(std::string& uid, DcmDataset& workitem);
    virtual OFCondition updateUPS(const std::string& uid, DcmDataset& items);
    virtual OFCondition getUPS(const std::string& uid, DcmDataset& result);
    virtual OFCondition deleteUPS(const std::string& uid);

    virtual void setMoveOriginatorApplicationEntityTitle(const std::string& /*value*/)
    {
    }

    virtual void setMoveOriginatorID(DIC_US /*value*/)
    {
    }

    virtual void setAutomationParams(const somi::net::Address& src, const somi::net::Address& local);

    DIC_US getLastStatusCode()
    {
        return m_lastStatusCode;
    }

    virtual bool getPeerStatistics(uint64_t* bytesReceived, uint64_t* bytesSent);

    /** sends a DIMSE-N request (any type except N-EVENT-REPORT) and waits for a response.
     *  Any event report requests incoming before the expected DIMSE-N-RSP are handled.
     *  If an event handler is registered, it is called for each received event report request.
     *  @param presId presentation context ID
     *  @param request DIMSE-N request message to be sent. All fields except DataSetType must be filled in.
     *  @param rqDataSet DICOM dataset to be sent with the request message, e.g. N-Set modification list,
     *    N-Action action information, or N-Create attribute list. Not applicable to N-Get or N-Delete.
     *  @param response the received response is passed back in this parameter if the method returns
     *    with success status. Content is undefined otherwise.
     *  @param statusDetail the status detail dataset of the received response is passed back in this
     *    parameter if the method returns with success status. Content is undefined otherwise.
     *  @param rspDataset the received response dataset is passed back in this
     *    parameter if the method returns with success status. Content is undefined otherwise.
     *  @return DIMSE_NORMAL if successful, an error code otherwise.
     */
    virtual OFCondition sendNRequest(T_ASC_PresentationContextID presId,
        T_DIMSE_Message& request,
        DcmDataset* rqDataSet,
        T_DIMSE_Message& response,
        DcmDataset*& statusDetail,
        DcmDataset*& rspDataset,
        SomiDcmNEventReportCallback* eventHandler = NULL);

    virtual unsigned int getTheirMaxPDUReceiveSize() const
    {
        return 0;
    }

    virtual std::string getTheirImplementationVersionName() const
    {
        return "";
    }

    virtual std::string getTheirImplementationClassUID() const
    {
        return "";
    }

    virtual std::string getApplicationContextName() const
    {
        return "";
    }

    virtual std::string getRespondingAPTitle() const
    {
        return "";
    }

    const somi::net::Address& getCallingAddress() const
    {
        return m_callingAddress;
    }

    const somi::net::Address& getCalledAddress() const
    {
        return m_calledAddress;
    }

protected:
    OFCondition init(std::unique_ptr<somi::net::Connection> conn,
        const somi::net::Address& callingAddress,
        const somi::net::Address& calledAddress,
        std::optional<unsigned int> idx_local_device,
        std::optional<unsigned int> idx_remote_device);

    void dumpNMessage(T_DIMSE_Message& msg, DcmItem* dataset, bool outgoing);

    DcmRepresentationParameter* getCodecRepParams(E_TransferSyntax xfer);
    /**
     * This function checks if the given dataset contains a SOPClassUID attribute and returns its value.
     * @param dataSet The dataset to be checked
     * @param sopClassUID The string to be filled with the SOPClassUID
     * @return true if the SOPClassUID was found, false otherwise
     */
    bool getSOPClassUID(DcmDataset* dataSet, std::string& sopClassUID);

    /**
     * This function selects the appropriate transfer syntax for sending the dataset.
     * @param dataSet The dataset to be checked
     * @param transferSyntaxes The list of transfer syntaxes to choose from
     * @return true if a suitable transfer syntax was found and set, false otherwise
     * @note This function is only available if compiled without SCU_DISABLE_CODECS defined
     */
    bool chooseSuitableRepresentation(DcmDataset* dataSet, const std::list<E_TransferSyntax>& transferSyntaxes);

    OFCondition selectPrefferedTransferSyntax(DcmDataset* dataSet, E_TransferSyntax ixfer);

protected:
    scu_context m_ctx;

    std::unique_ptr<somi::net::Connection> m_conn;

    somi::net::Address m_callingAddress;
    somi::net::Address m_calledAddress;

    std::optional<unsigned int> m_remote_device_idx;
    std::optional<unsigned int> m_local_device_idx;

    E_TransferSyntax m_networkTransferSyntax;

    unsigned int m_acse_timeout;

    bool m_showPresentationContexts;

    bool m_correctUIDPadding;

    bool m_bHasAutomationParams;
    somi::net::Address m_filter_src;
    somi::net::Address m_filter_local;

    DIC_US m_lastStatusCode;

    const std::string& getWorkPath() const
    {
        return m_ctx.workPath;
    }

    somi::lua::IInterpreterCreator* getScripting() const
    {
        return m_ctx.scripting;
    }

    // подготовка данные перед отправкой - запуск сценариев автоматизации, статистики и т д
    virtual OFCondition prepareDataForTransfer(std::unique_ptr<somi::data::object>& dataSet);
};

}
}
#endif  // NSSOMI_DICOM_SCU_H