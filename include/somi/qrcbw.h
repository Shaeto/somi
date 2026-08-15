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

#ifndef NSSOMI_DICOM_WORKLIST_FIND_HANDLER_H
#define NSSOMI_DICOM_WORKLIST_FIND_HANDLER_H

#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofvector.h>

#include <somi/net/session.h>
#include <somi/dataobj.h>
#include <somi/logfactory.h>

class DcmQueryRetrieveDatabaseStatus;
class DcmQueryRetrieveDatabaseHandle;

namespace somi
{

namespace qrcbw
{

// класс обращения к списку искомых данных
class QRListProvider : public SomiLogger
{
public:
    QRListProvider(DcmQueryRetrieveDatabaseHandle& dbQR,
        const std::string& charset,
        const std::string& ourAETitle,
        const std::string& scheduledStationAETitle);

    // установка идентификатора требуемого набора символов для результатов поиска
    OFCondition setCharset(const std::string& charset);

    // поиск записей
    OFCondition find(const somi::net::DicomSession& session,
        const T_DIMSE_C_FindRQ& request,
        const somi::data::object& dataset,
        bool full_preload,
        DcmQueryRetrieveDatabaseStatus& status);

    // загрузка записей из готового их списка
    OFCondition set(std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> list);

    const std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>>& getList() const
    {
        return m_list;
    }

    // получение следующей записи
    OFCondition next(std::unique_ptr<DcmDataset>& rec, DcmQueryRetrieveDatabaseStatus& status);

    // получение всех записей разом в виде списка
    std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> takeList()
    {
        return std::move(m_list);
    }

    // прерывает операцию доступа до данных
    void cancel(DcmQueryRetrieveDatabaseStatus& status);

protected:
    // внесение необходимых изменений в поля записи
    OFCondition fixupDataset(DcmDataset& dset);

private:
    /// мы в режиме проксирования ?
    bool m_proxyMode;

    /// код набора символов в котором должны быть представлены данные результата
    std::string m_charset;

    /// AE Title вызванного сервиса
    std::string m_ourAETitle;

    /// параметры AE Title станции назначения заказов
    std::string m_scheduledStationAETitle;

    /// текущая позиция курсора
    size_t m_pos;

    /// опциональные предварительно вычисленные данные
    std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> m_list;

    /// ссылка на СОМИ DICOM QR БД
    DcmQueryRetrieveDatabaseHandle& m_dbQR;
};

/** this class maintains the context information that is passed to the
 *  callback function called by DIMSE_findProvider.
 */
class QRList : public SomiLogger
{
public:
    /** constructor
     *  @param handle reference to database handle
     */
    QRList(const somi::net::DicomSession& sess,
        const std::string& scheduledStationAETitle,
        const std::string& charset,
        DcmQueryRetrieveDatabaseHandle& handle,
        bool hasAccess)
    : m_dbHandle(handle)
    , m_provider(handle, charset, sess.calledAE(), scheduledStationAETitle)
    , m_scheduledStationAETitle(scheduledStationAETitle)
    , m_session(sess)
    , m_hasAccessPermissions(hasAccess)
    {
    }

    ~QRList() override;

    /** return the dicom session parameters
     */
    const somi::net::DicomSession& getSession() const
    {
        return m_session;
    }

    /** callback handler called by the DIMSE_storeProvider callback function.
     *  @param cancelled (in) flag indicating whether a C-CANCEL was received
     *  @param request original find request (in)
     *  @param requestIdentifiers original find request identifiers (in)
     *  @param responseCount find response count (in)
     *  @param response find response (out)
     *  @param responseIdentifiers find response identifiers (out)
     *  @param stDetail status detail for find response (out)
     */
    void callbackHandler(bool cancelled,
        T_DIMSE_C_FindRQ* request,
        DcmDataset* requestIdentifiers,
        int responseCount,
        T_DIMSE_C_FindRSP* response,
        DcmDataset** responseIdentifiers,
        DcmDataset** stDetail);

private:
    /// reference to database handle
    DcmQueryRetrieveDatabaseHandle& m_dbHandle;

    /// провайдер данных
    somi::qrcbw::QRListProvider m_provider;

    /// параметры AE Title станции назначения заказов
    std::string m_scheduledStationAETitle;

    /// параметры сетевого подключения
    somi::net::DicomSession m_session;

    /// true if requestor has access permissions for this service
    bool m_hasAccessPermissions;
};

}
}
#endif  /// NSSOMI_DICOM_WORKLIST_FIND_HANDLER_H