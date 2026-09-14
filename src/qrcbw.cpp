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

#include <somi/qrcbw.h>
#include <dcmtk/dcmnet/diutil.h>
#include <somi/globals.h>
#include <somi/aes.h>
#include <somi/dataobj.h>
#include <somi/dcmqrdbs.h>
#include <somi/dcmqrdba.h>
#include <somi/automan.h>
#include <somi/proxies.h>
#include <somi/proxyman.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/dicom/path.h>
#include <somi/logfactory.h>
#include <somi/net/session.h>
#include <somi/properties/index.h>
#include <memory>
#include <cstdint>
#include <list>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace somi
{

namespace qrcbw
{

QRListProvider::QRListProvider(DcmQueryRetrieveDatabaseHandle& dbQR,
    const std::string& charset,
    const std::string& ourAETitle,
    const std::string& scheduledStationAETitle)
: m_proxyMode(false)
, m_charset(charset)
, m_ourAETitle(ourAETitle)
, m_scheduledStationAETitle(scheduledStationAETitle)
, m_pos(0)
, m_dbQR(dbQR)
{
}

OFCondition QRListProvider::setCharset(const std::string& charset)
{
    m_charset = charset;
    return EC_Normal;
}

void QRListProvider::cancel(DcmQueryRetrieveDatabaseStatus& status)
{
    if (!m_proxyMode)
    {
        m_dbQR.cancelWorklistRequest(&status);
    }
    else
    {
        status = STATUS_MOVE_Cancel_SubOperationsTerminatedDueToCancelIndication;
    }
}

// поиск записей
OFCondition QRListProvider::find(const somi::net::DicomSession& session,
    const T_DIMSE_C_FindRQ& request,
    const somi::data::object& dataset,
    bool full_preload,
    DcmQueryRetrieveDatabaseStatus& status)
{
    SomiProxyManager::index_type pentry;

    // производим поиск в БД - внешней или внутренней СОМИ
    if (getProxyManager()->isProxyRequest(request.AffectedSOPClassUID, session, dataset, pentry))
    {
        m_proxyMode = true;

        // switch logs to proxy log storage
        getProxyManager()->chainLog(this);

        /* start the proxy search */
        _somiVLOG_INFO("PROXY: Find Worklist SCP Request Identifiers:\n%s", dataset.toString().c_str());

        m_list.reset(new std::vector<std::unique_ptr<somi::data::object>>());
        if (m_list == nullptr)
            return EC_MemoryExhausted;

        if (getProxyRequestManager()
                ->proxyCFindRequest(pentry, request.AffectedSOPClassUID, request.Priority, session, dataset, *m_list)
                .bad())
        {
            status.setStatus(STATUS_FIND_Failed_UnableToProcess);
            _somiVLOG_ERR("Worklist SCP: Database: proxyCFindRequest Failed (%s):", DU_cfindStatusString(status.status()));
        }

        // на данный момент прокси загружает весь результат сразу
    }
    else
    {
        /* start the database search */
        _somiVLOG_INFO("Worklist SCP Request Identifiers:\n%s", dataset.toString().c_str());

        DcmDataset* dset = dataset.getDset();
        if (dset == nullptr)
        {
            status.setStatus(STATUS_FIND_Failed_UnableToProcess);
            return EC_IllegalParameter;
        }
        m_list.reset();
        OFCondition cond = m_dbQR.startWorklistRequest(
            request.AffectedSOPClassUID, *dset, &status, getAES()->get_aeDefaultMaxNumStudiesInFindResult());
        if (cond.bad())
        {
            status.setStatus(STATUS_FIND_Failed_UnableToProcess);
            _somiVLOG_ERR("Worklist SCP: Database: startFindRequest Failed (%s):", DU_cfindStatusString(status.status()));
            return EC_Normal;
        }

        if (full_preload)
        {
            // нужно загрузить весь список сразу
            m_list.reset(new std::vector<std::unique_ptr<somi::data::object>>());
            if (m_list == nullptr)
            {
                status.setStatus(STATUS_FIND_Failed_UnableToProcess);
                return EC_MemoryExhausted;
            }

            DcmDataset* responseIdentifiers;
            do
            {
                // для проглатывания ненужного нам статуса
                DcmQueryRetrieveDatabaseStatus status_;
                responseIdentifiers = nullptr;
                cond = m_dbQR.nextWorklistResponse(&responseIdentifiers, &status_);
                if (responseIdentifiers)
                {
                    // захватываем данные
                    m_list->emplace_back(new somi::data::object(responseIdentifiers, nullptr, nullptr, true));
                }
            } while (cond.good() && responseIdentifiers);
        }
    }
    return EC_Normal;
}

// загрузка записей из готового их списка
OFCondition QRListProvider::set(std::unique_ptr<std::vector<std::unique_ptr<somi::data::object>>> list)
{
    if (list == nullptr)
        return EC_IllegalParameter;

    m_pos = 0;
    m_list = std::move(list);

    return EC_Normal;
}

OFCondition QRListProvider::fixupDataset(DcmDataset& dset)
{
    // CS, производим конверсию наборов символов полей записи если это требуется
    if (m_charset.length())
    {
        std::string charset;
        dset.findAndGetOFStringArray(DCM_SpecificCharacterSet, charset);

        if (charset.empty())
            charset = "ISO_IR 100";  // should be moved to the handler config

        if (charset != m_charset)
        {
            OFCondition conv_result = dset.convertCharacterSet(charset, m_charset, DCMTypes::CF_discardIllegal, true);
            if (conv_result.good())
            {
                _somiVLOG_INFO(
                    "Response dataset converted from '%s' to '%s' character set", charset.c_str(), m_charset.c_str());
            }
            else
            {
                _somiVLOG_WARN("Failed to change response character set from '%s' to '%s': %s",
                    charset.c_str(),
                    m_charset.c_str(),
                    conv_result.text());
            }
        }
    }

    // устанавливаем Scheduled Station AE Title
    if (m_scheduledStationAETitle.length() > 0)
    {
        somi::data::object mo(&dset);

        somi::dicom::PathNodes dcm_path;

        if (somi::dicom::Path::separatePathNodes("(0040,0100)[0].(0040,0001)", false, dcm_path).good())
        {
            std::string strRes;
            long int intRes;
            double dblRes;

            somi::data::object::match_result mr = mo.getElement(dcm_path, strRes, intRes, dblRes);

            std::string new_aetitle;

            if (m_scheduledStationAETitle == "+")
            {
                new_aetitle = m_ourAETitle;
            }
            else
            {
                new_aetitle = m_scheduledStationAETitle;
            }

            if (mr == somi::data::object::morNotFound)
            {
                _somiVLOG_DEBUG("Inserting Scheduled Workstation AE Title field to '%s'", new_aetitle.c_str());
            }
            else
            {
                _somiVLOG_DEBUG(
                    "Replacing Scheduled Workstation AE Title field from '%s' to '%s'", strRes.c_str(), new_aetitle.c_str());
            }
            mo.setElement(dcm_path, new_aetitle);
        }
    }
    return EC_Normal;
}

// получение следующей записи
OFCondition QRListProvider::next(std::unique_ptr<DcmDataset>& rec, DcmQueryRetrieveDatabaseStatus& status)
{
    if (m_list.get() != nullptr)
    {
        // данные были загружены полностью
        if (m_pos >= m_list->size())
        {
            rec.reset();
            // записей больше нет
            status.setStatus(STATUS_Success);
        }
        else
        {
            const DcmDataset* dset = (*m_list)[m_pos++]->getDset();
            if (dset != nullptr)
            {
                // копируем данные
                rec.reset(new DcmDataset(*dset));
            }
            else
            {
                // считаем что записей больше нет
                rec.reset();
                status.setStatus(STATUS_Success);
            }
        }
    }
    else
    {
        DcmDataset* responseIdentifiers = nullptr;

        // необходимо запросить следующую запись у БД
        OFCondition cond = m_dbQR.nextWorklistResponse(&responseIdentifiers, &status);
        if (cond.bad() || responseIdentifiers == nullptr)
        {
            // считаем что записей больше нет
            if (DICOM_PENDING_STATUS(status.status()))
                status.setStatus(STATUS_Success);
        }
        // захватываем данные
        rec.reset(responseIdentifiers);
    }

    if (rec != nullptr)
    {
        // меняем запись согласно запросам клиента (charset) и настройкам
        fixupDataset(*rec);
    }

    return EC_Normal;
}

void QRList::callbackHandler(
    /* in */
    bool cancelled,
    T_DIMSE_C_FindRQ* request,
    DcmDataset* requestIdentifiers,
    int responseCount,
    /* out */
    T_DIMSE_C_FindRSP* response,
    DcmDataset** responseIdentifiers,
    DcmDataset** stDetail)
{
    DcmQueryRetrieveDatabaseStatus dbStatus(STATUS_Pending);

    // функтор установки статуса исполнения на выходе из функции
    auto cleanup = [this, &dbStatus, &stDetail, responseCount, &response, &responseIdentifiers](void*)
    {
        /* cleanup code here */

        /* set response status */
        response->DimseStatus = dbStatus.status();
        *stDetail = dbStatus.extractStatusDetail();

        if (infoLevelVerbosity())
        {
            _somiVLOG_INFO("Worklist SCP Response %d [status: %s]", responseCount, DU_cfindStatusString(dbStatus.status()));

            std::string temp_str;

            DIMSE_dumpMessage(temp_str, *response, DIMSE_INCOMING);

            if (DICOM_PENDING_STATUS(dbStatus.status()) && (responseIdentifiers != nullptr)
                && (*responseIdentifiers != nullptr))
            {
                std::stringstream stream;
                stream << "Worklist SCP Response Identifiers: ";
                stream << DcmObject::PrintHelper(**responseIdentifiers, DCMTypes::PF_shortenLongTagValues);
                temp_str += stream.str();
            }
            if (*stDetail)
            {
                std::stringstream stream;
                stream << "Status detail: ";
                stream << DcmObject::PrintHelper(**stDetail, DCMTypes::PF_shortenLongTagValues);
                temp_str += stream.str();
            }

            _somiLOG_INFO(temp_str);
        }
    };

    // исполнитель кода очистки состояния функции на выходе
    std::unique_ptr<void, decltype(cleanup)> scope_guard(reinterpret_cast<void*>((std::uintptr_t) 1), cleanup);

    if (!request || !requestIdentifiers)
    {
        dbStatus.setStatus(STATUS_FIND_Failed_UnableToProcess);
        return;
    }

    if (responseCount == 1)
    {
        /* start the database search */
        if (infoLevelVerbosity())
        {
            std::ostringstream logstr;
            requestIdentifiers->print(logstr);
            _somiVLOG_INFO("Worklist SCP Request Identifiers:\n%s", logstr.str().c_str());
        }
    }

    if (!m_hasAccessPermissions)
    {
        dbStatus.setStatus(STATUS_FIND_Failed_UnableToProcess);
        dbStatus.putErrorComments("Access Denied.");

        _somiLOG_ERR("Worklist SCP: startFindRequest Failed (Access Denied)");
        return;
    }

    if (responseCount == 1)
    {
        // фаза опроса источников данных

        // данные запроса
        std::unique_ptr<somi::data::object> reqmo = std::make_unique<somi::data::object>(requestIdentifiers);
        reqmo->setNetworkParams(m_session);

        // запрашиваем у системы автоматизации исполнение сценариев на событие запроса
        somi::automation::Manager::EventInDICOMListRequestContext req_ctx(std::move(reqmo));
        bool req_scn_processed = false;
        OFCondition cond = getAutomationManager()->eventInDICOMCFindWorklistRequest(
            m_session.callingAddress(), m_session.calledAddress(), req_ctx, req_scn_processed, this);

        if (cond.bad())
        {
            // исполнение завершилось неудачей
            dbStatus.setStatus(STATUS_FIND_Failed_UnableToProcess);
            dbStatus.putErrorComments(cond.text());
            _somiVLOG_WARN("C-Find Worklist request transformation failed: %s", cond.text());
            return;
        }

        // забираем обратно данные запроса
        reqmo = std::move(req_ctx.dataset);

        if (req_scn_processed)
        {
            // проверяем сформирован ли результирующий список (опция)
            if (req_ctx.list != nullptr)
            {
                _somiVLOG_INFO("C-Find Worklist request scenario generated response containing list of %u records",
                    static_cast<unsigned int>(req_ctx.list->size()));

                // сценарий вернул список, отдадим клиенту его
                if (m_provider.set(std::move(req_ctx.list)).bad())
                {
                    dbStatus.setStatus(STATUS_FIND_Failed_UnableToProcess);
                    return;
                }
            }
            if (req_ctx.DIMSE_Status.has_value())
            {
                // сценарий установил DIMSE Status
                dbStatus.setStatus(req_ctx.DIMSE_Status.value());
                _somiVLOG_INFO("C-Find Worklist request scenario changed DIMSE status to %04X",
                    (unsigned int) req_ctx.DIMSE_Status.value());
            }
            if (req_ctx.DIMSE_Details.has_value())
            {
                // сценарий установил DIMSE Error Comments
                dbStatus.putErrorComments(req_ctx.DIMSE_Details.value());
            }
            _somiLOG_WARN("C-Find Worklist request is transformated!");
            std::string temp_str;
            _somiVLOG_INFO("Transformated Find Worklist Request:\n%s",
                DIMSE_dumpMessage(temp_str, *request, DIMSE_INCOMING, (reqmo == nullptr) ? nullptr : reqmo->getDset()).c_str());
        }

        if (reqmo == nullptr)
        {
            // без запроса мы продолжать не можем
            _somiLOG_WARN("Request dataset was deleted by automation scnenarious, can not continue");
            if (DICOM_PENDING_STATUS(dbStatus.status()))
                dbStatus.setStatus(STATUS_FIND_Failed_UnableToProcess);
            return;
        }

        if (reqmo->rejected())
        {
            // вызван dicom:reject()
            _somiLOG_WARN("Request dataset was rejected by automation scnenarious, can not continue");
            if (DICOM_PENDING_STATUS(dbStatus.status()))
                dbStatus.setStatus(STATUS_FIND_Failed_UnableToProcess);
            return;
        }

        // определяем запрошенный клиентом charset
        std::string requestedCharset;
        reqmo->getElementAsString(requestedCharset, DCM_SpecificCharacterSet);
        if (requestedCharset.length())
        {
            // TODO: validate character set name ?
            m_provider.setCharset(requestedCharset);
            _somiVLOG_INFO("Set required character set to [%s]", requestedCharset.c_str());
        }

        // мы всё еще в статусе продолжения операции поиска ?
        if (DICOM_PENDING_STATUS(dbStatus.status()))
        {
            // запрашиваем список сценариев события ответа на запрос у системы автоматизации
            std::list<std::shared_ptr<somi::automation::Manager::Scenario>> scns;
            OFCondition scn_cond = getAutomationManager()->eventInDICOMCFindWorklistResponseScenario(
                m_session.callingAddress(), m_session.calledAddress(), *reqmo, scns, this);

            bool rsp_automation_required = scn_cond.good() && scns.size() != 0;

            // автоматизация нам вернула всё что смогла, если данных всё еще нет то начинаем поиск
            if (m_provider.getList().get() == nullptr)
            {
                // производим поиск и если ранее был найден сценарий ответа то грузим данные полностью
                cond = m_provider.find(m_session, *request, *reqmo, rsp_automation_required, dbStatus);
                if (cond.bad())
                {
                    _somiVLOG_WARN("Failed to start search: %s", cond.text());
                    dbStatus.setStatus(STATUS_FIND_Failed_UnableToProcess);
                    return;
                }
            }

            if (rsp_automation_required)
            {
                // время запуска сценариев обработки данных ответа

                if (m_provider.getList().get() == nullptr)
                {
                    std::string temp_str = "Response list not loaded, can not continue to execute "
                        + std::to_string(scns.size()) + " automation tasks";
                    _somiLOG_ERR(temp_str);
                    dbStatus.setStatus(STATUS_FIND_Failed_UnableToProcess);
                    dbStatus.putErrorComments(temp_str);
                    return;
                }

                // запрашиваем исполнение сценариев
                somi::automation::Manager::EventInDICOMListResponseContext rsp_ctx(reqmo.get(), m_provider.takeList());
                cond = getAutomationManager()->eventInDICOMCFindWorklistResponse(scns, rsp_ctx, this);
                if (cond.bad())
                {
                    // сценарии завершились неуспешно
                    dbStatus.setStatus(STATUS_FIND_Failed_UnableToProcess);
                    dbStatus.putErrorComments(cond.text());
                    _somiVLOG_WARN("C-Find Worklist response transformation failed: %s", cond.text());
                    return;
                }

                // забираем обратно список ответов
                if (m_provider.set(std::move(rsp_ctx.list)).bad())
                {
                    dbStatus.setStatus(STATUS_FIND_Failed_UnableToProcess);
                    return;
                }

                if (scns.size() != 0)
                {
                    if (rsp_ctx.DIMSE_Status.has_value())
                    {
                        // сценарий установил DIMSE Status
                        dbStatus.setStatus(rsp_ctx.DIMSE_Status.value());
                        _somiVLOG_INFO("C-Find Worklist response scenario changed DIMSE status to %04X",
                            (unsigned int) req_ctx.DIMSE_Status.value());
                    }
                    if (rsp_ctx.DIMSE_Details.has_value())
                    {
                        // сценарий установил DIMSE Error Comments
                        dbStatus.putErrorComments(rsp_ctx.DIMSE_Details.value());
                    }
                    _somiLOG_WARN("C-Find Worklist response is transformated!");
                }
            }
        }
    }

    // фаза два - возвращаем клиенту одну запись за раз из списка результатов

    /* only cancel if we have pending responses */
    if (cancelled && DICOM_PENDING_STATUS(dbStatus.status()))
    {
        m_provider.cancel(dbStatus);
    }

    if (DICOM_PENDING_STATUS(dbStatus.status()))
    {
        std::unique_ptr<DcmDataset> rec;
        OFCondition cond = m_provider.next(rec, dbStatus);
        if (cond.good())
        {
            *responseIdentifiers = rec.release();
        }
        else
        {
            *responseIdentifiers = nullptr;
        }
    }
}

QRList::~QRList()
{
}

}
}
