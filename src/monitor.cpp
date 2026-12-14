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

#include <somi/globals.h>
#include <somi/logaccess.h>
#include <somi/utils/utils.h>
#include <somi/aes.h>
#include <somi/remoteaes.h>
#include <somi/dicom/scu.h>
#include <somi/monitor.h>
#include <somi/properties/library.h>
#include <somi/properties/man.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/properties/aeremoteentry.h>
#include <somi/properties/aeremotetable.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/index.h>
#include <somi/worker.h>
#include <algorithm>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <utility>

namespace somi
{

namespace dicom
{

// worker
HostMonitorWorker::HostMonitorWorker(uint64_t worker_id)
: somi::parallel::worker(worker_id)
, m_id()
, m_scu(nullptr)
, m_echo_status(false)
, m_numPresentationCtx(1)
, m_numXferSyntaxes(1)
{
}

HostMonitorWorker::~HostMonitorWorker()
{
}

bool HostMonitorWorker::open(SomiAeRemoteManager::index_type id, std::string myAE)
{
    m_id = id;

    if (getAES()
            ->getRemoteAEManager()
            ->openSCU(
                somi::net::Address(somi::net::Scheme::Type::any, somi::net::Host(""), somi::net::Port(), myAE), id, m_scu, 0)
            .bad())
    {
        return false;
    }

    // copy connection id from scu object, we need this for chained logging
    setLogChainId(m_scu->getLogChainId());

    return true;
}

void HostMonitorWorker::run()
{
    OFCondition cond;

    m_echo_status = false;

    if (m_scu->createAssociation().good())
    {
        /* DICOM standard transfer syntaxes */
        static const char* transferSyntaxes[] = { UID_LittleEndianImplicitTransferSyntax, /* default xfer syntax first */
            UID_LittleEndianExplicitTransferSyntax,
            UID_BigEndianExplicitTransferSyntax,
            UID_JPEGProcess1TransferSyntax,
            UID_JPEGProcess2_4TransferSyntax,
            UID_JPEGProcess3_5TransferSyntax,
            UID_JPEGProcess6_8TransferSyntax,
            UID_JPEGProcess7_9TransferSyntax,
            UID_JPEGProcess10_12TransferSyntax,
            UID_JPEGProcess11_13TransferSyntax,
            UID_JPEGProcess14TransferSyntax,
            UID_JPEGProcess15TransferSyntax,
            UID_JPEGProcess16_18TransferSyntax,
            UID_JPEGProcess17_19TransferSyntax,
            UID_JPEGProcess20_22TransferSyntax,
            UID_JPEGProcess21_23TransferSyntax,
            UID_JPEGProcess24_26TransferSyntax,
            UID_JPEGProcess25_27TransferSyntax,
            UID_JPEGProcess28TransferSyntax,
            UID_JPEGProcess29TransferSyntax,
            UID_JPEGProcess14SV1TransferSyntax,
            UID_RLELosslessTransferSyntax,
            UID_JPEGLSLosslessTransferSyntax,
            UID_JPEGLSLossyTransferSyntax,
            UID_DeflatedExplicitVRLittleEndianTransferSyntax,
            UID_JPEG2000LosslessOnlyTransferSyntax,
            UID_JPEG2000TransferSyntax,
            UID_MPEG2MainProfileAtMainLevelTransferSyntax,
            UID_JPEG2000Part2MulticomponentImageCompressionLosslessOnlyTransferSyntax,
            UID_JPEG2000Part2MulticomponentImageCompressionTransferSyntax };

        /* Set the presentation contexts which will be negotiated */
        /* when the network connection will be established */
        m_scu->setNetworkTransferSyntax(EXS_LittleEndianImplicit);
        for (unsigned long ii = 0; ii < m_numPresentationCtx; ii++)
        {
            std::list<std::string> syntaxes;

            syntaxes.push_back(transferSyntaxes[0]);

            cond = m_scu->addPresentationContext(UID_VerificationSOPClass, syntaxes);
            if (cond.bad())
            {
                _somiVLOG_WARN("Unable to add presentation context #%lu, %s", ii, cond.text());
                return;
            }
        }

        if (m_scu->requestAssociation().good())
        {
            m_echo_status = m_scu->echo().good();
        }

        getAccessLogger()->OnDicomMonitor(
            somi::net::DicomSession(getLogChainId(), m_scu->getCallingAddress(), m_scu->getCalledAddress()), m_echo_status);
    }
}

// manager
HostMonitor::HostMonitor(unsigned int max_workers)
: somi::parallel::activemanager(max_workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_DICOM_MONITOR_MANAGER_LOG)
, m_myAE("MONITOR")
, m_update_interval(0)
{
}

HostMonitor::~HostMonitor(void)
{
}

void HostMonitor::workBegin()
{
    m_update_interval = getUpTimeSeconds() + 5;

    somi::parallel::worker::workBegin();

    using namespace somi::props;

    getPropertiesManager()->persistence().get_aeRemoteTable().addEventListener(TableEntity<AeRemoteTable>::EventType::kAny,
        "somi::dicom::HostMonitor",
        [this](auto event,
            const auto& index,
            const auto& entry,
            [[maybe_unused]] const auto& change_mask,
            [[maybe_unused]] const auto& entry_meta)
        {
            switch (event)
            {
                case TableEntity<AeRemoteTable>::EventType::kAdd:
                case TableEntity<AeRemoteTable>::EventType::kSet:
                case TableEntity<AeRemoteTable>::EventType::kLoad:
                    if (entry.enabled && entry.checkConnection > 0)
                    {
                        // добавлено удалённое устройство имеющее признак необходимости мониторинга
                        auto locker = acquireManagerWriteLock();
                        auto it = m_tasks.find(index);
                        if (it == m_tasks.end())
                        {
                            m_tasks.insert(
                                { index, { true, entry.checkConnection, getUpTimeSeconds() + entry.checkConnection } });
                        }
                        else
                        {
                            it->second.runInterval = entry.checkConnection;
                            it->second.nextRunTime
                                = std::min(it->second.nextRunTime, getUpTimeSeconds() + entry.checkConnection);
                        }
                    }
                    else
                    {
                        auto locker = acquireManagerWriteLock();
                        // удаляем задачу мониторинга если параметры не подходят
                        m_tasks.erase(index);
                    }
                    break;
                case TableEntity<AeRemoteTable>::EventType::kRemove:
                {
                    // запись удалённого устройства исчезла, реагируем
                    auto locker = acquireManagerWriteLock();
                    m_tasks.erase(index);
                }
                break;
                default:
                    break;
            }
        });
}

void HostMonitor::manage()
{
    // обновляем результаты мониторинга в таблице удалённых устройств
    // в контексте функтора установлена блокировка менеджера на запись
    enumWorkers(
        [this](const auto& worker_) -> bool
        {
            const HostMonitorWorker& w = static_cast<const HostMonitorWorker&>(worker_);
            if (w.isWorkDone())
            {
                // сообщаем статус таблице записей устройств
                getAES()->getRemoteAEManager()->report_aeRemoteLastCheckConnectionStatus(w.getID(),
                    w.getStatus() ? somi::props::AeRemoteEntry::LastCheckConnectionStatus::kDccAlive
                                  : somi::props::AeRemoteEntry::LastCheckConnectionStatus::kDccDied);

                auto it = m_tasks.find(w.getID());
                if (it != m_tasks.end())
                {
                    // разрешаем запуск мониторинга для этого устройства
                    it->second.runnable = true;
                }
            }
            return true;
        });

    // вызываем этап обработки завершённых задач и генерации новых
    somi::parallel::activemanager::manage();
}

void HostMonitor::workDone()
{
    using namespace somi::props;

    getPropertiesManager()->persistence().get_aeRemoteTable().removeEventListener(
        TableEntity<AeRemoteTable>::EventType::kAny, "somi::dicom::HostMonitor");

    somi::parallel::worker::workDone();
}

std::unique_ptr<somi::worker> HostMonitor::makeNextWorker(somi::worker::worker_id_t id)
{
    // функция работает под исключельной блокировкой
    uint64_t uptime = getUpTimeSeconds();
    if (uptime < m_update_interval)
        return nullptr;
    // запускаем новые задачи не чаще чем раз в 5 секунд
    m_update_interval = uptime + 5;

    for (auto& [index, task] : m_tasks)
    {
        if (task.runnable && task.nextRunTime <= uptime)
        {
            std::unique_ptr<HostMonitorWorker> hm = std::make_unique<HostMonitorWorker>(id);
            if (hm != nullptr && hm->open(index, m_myAE))
            {
                task.runnable = false;
                task.nextRunTime = uptime + task.runInterval;
                return hm;
            }
        }
    }
    return nullptr;
}

}
}
