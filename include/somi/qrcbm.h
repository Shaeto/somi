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

#ifndef NSSOMI_DICOM_DATA_MOVE_HANDLER_H
#define NSSOMI_DICOM_DATA_MOVE_HANDLER_H

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/dcmnet/dimse.h>

#include <somi/logfactory.h>
#include <somi/net/session.h>
#include <somi/dsi.h>
#include <somi/dicom/scu.h>
#include <somi/net/address.h>
#include <somi/incoming.h>

class DcmQueryRetrieveDatabaseHandle;
class DcmQueryRetrieveDatabaseStatus;
class SomiCMoveSynchronizedCallbackPostBox;

namespace somi
{

namespace qrcbm
{

// класс обращения к списку искомых данных
class QRDataProvider : public SomiLogger
{
public:
    QRDataProvider(DcmQueryRetrieveDatabaseHandle& dbQR);

    // поиск записей
    OFCondition find(const somi::net::DicomSession& session,
        const T_DIMSE_C_MoveRQ& request,
        const somi::data::object& dataset,
        std::unordered_map<std::string, std::unordered_map<std::string, int>>& transferSyntaxes,
        DcmQueryRetrieveDatabaseStatus& status);

    // загрузка записей из готового их списка
    OFCondition set(std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> list);

    const std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>>& getList() const
    {
        return m_list;
    }

    // получение сведений о следующем объекте для отправки
    OFCondition next(somi::net::DicomSession& sopSession,
        std::string& SOPClassUID,
        std::string& SOPInstanceUID,
        std::string& TransferSyntaxUID,
        std::string& imageFileName,
        bool& removeFileFlag,
        unsigned int& nRemaining,
        DcmQueryRetrieveDatabaseStatus& status);

    // получение всех записей разом в виде списка
    std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> takeList()
    {
        return std::move(m_list);
    }

    // прерывает операцию доступа до данных
    void cancel(DcmQueryRetrieveDatabaseStatus& status);

protected:
private:
    /// мы в режиме проксирования ?
    bool m_proxyMode;

    /// proxy synchronized data storage
    std::shared_ptr<SomiCMoveSynchronizedCallbackPostBox> m_box;

    /// текущая позиция курсора
    size_t m_pos;

    /// опциональные предварительно вычисленные данные
    std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> m_list;

    /// ссылка на СОМИ DICOM QR БД
    DcmQueryRetrieveDatabaseHandle& m_dbQR;
};

/** this class maintains the context information that is passed to the
 *  callback function called by DIMSE_moveProvider.
 */
class QRData : public SomiLogger
{
public:
    /** constructor
     *  @param session network session parameters
     *  @param handle reference to database handle
     *  @param priority DIMSE priority
     */
    QRData(const somi::net::DicomSession& session,
        DcmQueryRetrieveDatabaseHandle& handle,
        bool restrictMoveToSameAE,
        bool restrictMoveToSameHost,
        [[maybe_unused]] bool restrictMoveToSameVendor,
        T_DIMSE_Priority priority,
        bool hasAccess,
        std::optional<somi::incoming::CallManager::index_type> aeicProgressStatus = std::nullopt)
    : m_dbHandle(handle)
    , m_provider(handle)
    , m_priority(priority)
    , assocStarted(false)
    , m_session(session)
    , failAllSubOperations(false)
    , failedUIDs()
    , nRemaining(0)
    , nCompleted(0)
    , nFailed(0)
    , nWarning(0)
    , m_restrictMoveToSameAE(restrictMoveToSameAE)
    , m_restrictMoveToSameHost(restrictMoveToSameHost)
    , m_allow_renegotiation_alg(true)
    , m_aeicProgressStatus(aeicProgressStatus)
    , hasAccessPermissions(hasAccess)
    {
        (void) m_dbHandle;
    }

    ~QRData() override;

    /** callback handler called by the DIMSE_storeProvider callback function.
     *  @param cancelled (in) flag indicating whether a C-CANCEL was received
     *  @param request original move request (in)
     *  @param requestIdentifiers original move request identifiers (in)
     *  @param responseCount move response count (in)
     *  @param response move response (out)
     *  @param stDetail status detail for move response (out)
     *  @param responseIdentifiers move response identifiers (out)
     */
    void callbackHandler(
        /* in */
        bool cancelled,
        T_DIMSE_C_MoveRQ* request,
        DcmDataset* requestIdentifiers,
        int responseCount,
        /* out */
        T_DIMSE_C_MoveRSP* response,
        DcmDataset** stDetail,
        DcmDataset** responseIdentifiers);

    /** set the Network Interface under which this application operates
     *  @param interface, is copied into this object.
     */
    void setOurInterface(const std::string& node)
    {
        ourInterface = node;
    }

private:
    void addFailedUIDInstance(const std::string& sopInstance);

    OFCondition performMoveSubOp(const somi::net::DicomSession& sopSession,
        const std::string& sopClass,
        const std::string& sopInstance,
        const std::string& fname);

    OFCondition buildSubAssociation(const std::string& firstObjFilePath,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& syntaxes);

    OFCondition closeSubAssociation();

    OFCondition moveNextImage(DcmQueryRetrieveDatabaseStatus& dbStatus);

    void buildFailedInstanceList(DcmDataset** rspIds);

    OFCondition getMoveDestination(const std::string& origPeer,
        const std::string& origAE,
        somi::net::Address callingAddress,
        somi::net::Address calledAddress,
        std::unique_ptr<somi::dicom::scu>& scu,
        bool& allow_renegotiation_alg);

    /// reference to database handle
    DcmQueryRetrieveDatabaseHandle& m_dbHandle;

    /// провайдер списка данных
    somi::qrcbm::QRDataProvider m_provider;

    /// priority of move request
#if defined(__clang__)
    [[maybe_unused]]
#endif
    T_DIMSE_Priority m_priority;

    /// true if association is established
    bool assocStarted;

    /// association network parameters (session)
    somi::net::DicomSession m_session;

    /// our preferred network interface
    std::string ourInterface;

    /// destination title for move
    std::string dstAETitle;

    /// true if we want to report rest of objects as failed instances
    bool failAllSubOperations;

    /// instance UIDs of failed store sub-ops
    std::string failedUIDs;

    /// number of remaining sub-operations
    unsigned int nRemaining;

    /// number of completed sub-operations
    unsigned int nCompleted;

    /// number of failed sub-operations
    unsigned int nFailed;

    /// number of completed sub-operations that causes warnings
    unsigned int nWarning;

    /// true if send only to same AE (requestor AE)
    bool m_restrictMoveToSameAE;

    /// true if send only to same Host (requestor host)
    bool m_restrictMoveToSameHost;

    /// list of transfer syntaxes found in requested data set
    std::unordered_map<std::string, std::unordered_map<std::string, int>> m_transferSyntaxes;

    /// pointer to network structure used for requesting C-STORE sub-associations
    std::unique_ptr<somi::dicom::scu> m_subSCU;

    /// allow enhanced (re)-negotiation for specific transfer syntaxes
    bool m_allow_renegotiation_alg;

    /// C_Move progress handler
    std::optional<somi::incoming::CallManager::index_type> m_aeicProgressStatus;

    /// true if requestor has access permissions for this service
    bool hasAccessPermissions;
};

}
}

#endif  /// NSSOMI_DICOM_DATA_MOVE_HANDLER_H