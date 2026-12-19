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

#ifndef NSSOMI_DICOM_DATA_GET_HANDLER_H
#define NSSOMI_DICOM_DATA_GET_HANDLER_H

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

namespace qrcbg
{

// класс обращения к списку искомых данных
class QRDataProvider : public SomiLogger
{
public:
    QRDataProvider(DcmQueryRetrieveDatabaseHandle& dbQR);

    // поиск записей
    OFCondition find(const somi::net::DicomSession& session,
        const T_DIMSE_C_GetRQ& request,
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
 *  callback function called by DIMSE_getProvider.
 */
class QRData : public SomiLogger
{
public:
    /** constructor
     *  @param handle reference to database handle
     *  @param priorstatus prior DIMSE status
     *  @param origassoc pointer to DIMSE association
     *  @param origmsgid DIMSE message ID
     *  @param origpresid presentation context ID
     *  @param pr DIMSE priority
     *  @param hasAccess
     */
    QRData(const somi::net::DicomSession& session,
        DcmQueryRetrieveDatabaseHandle& handle,
        T_ASC_Association* origassoc,
        DIC_US origmsgid,
        T_ASC_PresentationContextID origpresid,
        T_DIMSE_Priority priority_,
        bool hasAccess,
        std::optional<somi::incoming::CallManager::index_type> aeicProgressStatus = std::nullopt)
    : m_dbHandle(handle)
    , m_provider(handle)
    , m_origassoc(origassoc)
    , m_origmsgid(origmsgid)
    , m_origpresid(origpresid)
    , priority(priority_)
    , m_session(session)
    , m_failAllSubOperations(false)
    , failedUIDs()
    , nRemaining(0)
    , nCompleted(0)
    , nFailed(0)
    , nWarning(0)
    , m_aeicProgressStatus(aeicProgressStatus)
    , hasAccessPermissions(hasAccess)
    {
        (void) m_dbHandle;
        (void) m_failAllSubOperations;
    }

    ~QRData() override;

    /** callback handler called by the DIMSE_storeProvider callback function.
     *  @param cancelled (in) flag indicating whether a C-CANCEL was received
     *  @param request original get request (in)
     *  @param requestIdentifiers original get request identifiers (in)
     *  @param responseCount get response count (in)
     *  @param response get response (out)
     *  @param stDetail status detail for get response (out)
     *  @param responseIdentifiers get response identifiers (out)
     */
    void callbackHandler(
        /* in */
        bool cancelled,
        T_DIMSE_C_GetRQ* request,
        DcmDataset* requestIdentifiers,
        int responseCount,
        /* out */
        T_DIMSE_C_GetRSP* response,
        DcmDataset** stDetail,
        DcmDataset** responseIdentifiers);

private:
    void addFailedUIDInstance(const std::string& sopInstance);

    OFCondition performGetSubOp(const std::string& sopClass,
        const std::string& sopXfr,
        const std::string& sopInstance,
        const std::string& fname,
        bool& cancelled);

    OFCondition getNextImage(DcmQueryRetrieveDatabaseStatus& dbStatus);

    void buildFailedInstanceList(DcmDataset** rspIds);

    /// reference to database handle
    DcmQueryRetrieveDatabaseHandle& m_dbHandle;

    /// провайдер списка данных
    somi::qrcbg::QRDataProvider m_provider;

    /// указатель на DICOM ассоциацию
    T_ASC_Association* m_origassoc;

    /// идентификатор исходного сообщения
    DIC_US m_origmsgid;

    /// идентификатор исходной конфигурации представления данных
    T_ASC_PresentationContextID m_origpresid;

    /// priority of get request
#if defined(__clang__)
    [[maybe_unused]]
#endif
    T_DIMSE_Priority priority;

    /// association network parameters (session)
    somi::net::DicomSession m_session;

    /// true if we want to report rest of objects as failed instances
    bool m_failAllSubOperations;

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

    /// list of transfer syntaxes found in requested data set
    std::unordered_map<std::string, std::unordered_map<std::string, int>> m_transferSyntaxes;

    /// C_Get progress handler
    std::optional<somi::incoming::CallManager::index_type> m_aeicProgressStatus;

    /// true if requestor has access permissions for this service
    bool hasAccessPermissions;
};

}
}

#endif  /// NSSOMI_DICOM_DATA_GET_HANDLER_H