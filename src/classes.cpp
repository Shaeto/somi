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

#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <somi/globals.h>
#include <somi/properties/library.h>
#include <somi/logger/library.h>
#include <somi/classes.h>
#include <somi/dicom/uid/list.h>
#include <somi/dicom/access.h>
#include <somi/dicom/conformance.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/dul.h>
#include <dcmtk/dcmnet/lst.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stddef.h>
#include <somi/dicom/syntax.h>
#include <somi/logfactory.h>
#include <somi/net/session.h>
#include <somi/properties/aeaclentry.h>
#include <somi/properties/entities.h>
#include <somi/properties/entity.h>
#include <somi/properties/index.h>
#include <algorithm>
#include <functional>
#include <list>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#ifndef CLASSES_DISABLE_AES
#include <somi/aes.h>
#include <somi/localaes.h>
#include <somi/remoteaes.h>
#include <somi/properties/man.h>
#endif

SomiAeSOPClassManager::SomiAeSOPClassManager() : SomiLogger(somi::log::getFactory(), SOMI_AEMANAGER_LOG)
{
    m_opened = false;
}

SomiAeSOPClassManager::~SomiAeSOPClassManager()
{
}

bool SomiAeSOPClassManager::open()
{
    if (m_opened)
        return true;

    m_opened = true;

    return true;
}

static OFCondition iterateRequestedPresentationContexts(
    T_ASC_Parameters& params, std::function<bool(T_ASC_Parameters&, DUL_PRESENTATIONCONTEXT&)> handler)
{
    if (!params.DULparams.requestedPresentationContext)
        return EC_IllegalCall;

    DUL_PRESENTATIONCONTEXT* presentationCtx
        = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(&params.DULparams.requestedPresentationContext));
    (void) LST_Position(&params.DULparams.requestedPresentationContext, reinterpret_cast<LST_NODE*>(presentationCtx));
    while (presentationCtx != NULL)
    {
        handler(params, *presentationCtx);

        presentationCtx = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(&params.DULparams.requestedPresentationContext));
    }

    return EC_Normal;
}

static DUL_PRESENTATIONCONTEXT* findPresentationContextID(LST_HEAD* head, T_ASC_PresentationContextID presentationContextID)
{
    DUL_PRESENTATIONCONTEXT* pc;
    LST_HEAD** l;
    bool found = false;

    if (head == NULL)
        return NULL;

    l = &head;

    pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Head(l));
    (void) LST_Position(l, reinterpret_cast<LST_NODE*>(pc));

    while (pc && !found)
    {
        if (pc->presentationContextID == presentationContextID)
        {
            found = true;
        }
        else
        {
            pc = reinterpret_cast<DUL_PRESENTATIONCONTEXT*>(LST_Next(l));
        }
    }
    return pc;
}

static OFCondition acceptPresentationContext(
    T_ASC_Parameters& params, DUL_PRESENTATIONCONTEXT& proposedContext, const char* transferSyntax, DUL_SC_ROLE acceptedRole)
{
    DUL_PRESENTATIONCONTEXT* acceptedContext;
    OFCondition cond = EC_Normal;
    LST_HEAD* lst;

    OFStandard::strlcpy(proposedContext.acceptedTransferSyntax, transferSyntax, sizeof(proposedContext.acceptedTransferSyntax));

    /* we want to mark this proposed context as being ok */
    proposedContext.result = ASC_P_ACCEPTANCE;
    proposedContext.acceptedSCRole = acceptedRole;

    acceptedContext
        = findPresentationContextID(params.DULparams.acceptedPresentationContext, proposedContext.presentationContextID);

    if (acceptedContext != NULL)
    {
        /* it is already in the list, mark it as accepted */
        acceptedContext->result = ASC_P_ACCEPTANCE;
        OFStandard::strlcpy(
            acceptedContext->abstractSyntax, proposedContext.abstractSyntax, sizeof(acceptedContext->abstractSyntax));
        OFStandard::strlcpy(
            acceptedContext->acceptedTransferSyntax, transferSyntax, sizeof(acceptedContext->acceptedTransferSyntax));
        acceptedContext->proposedSCRole = proposedContext.proposedSCRole;
        acceptedContext->acceptedSCRole = acceptedRole;
    }
    else
    {
        /*
         * make a new presentation context, mark it as accepted and add to
         * end of accepted list
         */

        cond = DUL_MakePresentationCtx(&acceptedContext,
            proposedContext.proposedSCRole,
            acceptedRole,
            proposedContext.presentationContextID,
            ASC_P_ACCEPTANCE,
            proposedContext.abstractSyntax,
            const_cast<char*>(transferSyntax),
            NULL);
        if (cond.bad())
            return cond;

        lst = params.DULparams.acceptedPresentationContext;
        if (lst == NULL)
        {
            lst = LST_Create();
            if (lst == NULL)
                return EC_MemoryExhausted;
        }

        LST_Enqueue(&lst, reinterpret_cast<LST_NODE*>(acceptedContext));
        params.DULparams.acceptedPresentationContext = lst;
    }
    return EC_Normal;
}

static OFCondition refusePresentationContext(
    T_ASC_Parameters& params, DUL_PRESENTATIONCONTEXT& proposedContext, T_ASC_P_ResultReason resultReason)
{
    DUL_PRESENTATIONCONTEXT* acceptedContext;
    OFCondition cond = EC_Normal;
    LST_HEAD* lst;

    /* we want to mark this proposed context as being refused */
    proposedContext.result = OFstatic_cast(unsigned char, resultReason);

    acceptedContext
        = findPresentationContextID(params.DULparams.acceptedPresentationContext, proposedContext.presentationContextID);

    if (acceptedContext != NULL)
    {
        /* it is already in the list, mark it as refused */
        acceptedContext->result = OFstatic_cast(unsigned char, resultReason);
        OFStandard::strlcpy(
            acceptedContext->abstractSyntax, proposedContext.abstractSyntax, sizeof(acceptedContext->abstractSyntax));
        /* we must send back a transfer syntax even though this
         * presentation context is refused.  Some software implementations
         * seem to get confused if we don't.
         */
        OFStandard::strlcpy(acceptedContext->acceptedTransferSyntax,
            UID_LittleEndianImplicitTransferSyntax,
            sizeof(acceptedContext->acceptedTransferSyntax));
    }
    else
    {
        /*
         * make a new presentation context, mark it as refused and add to end
         * of accepted list -- yes, even though it is refused, refused
         * presentation contexts must still be sent back
         */
        /* we must send back a transfer syntax even though this
         * presentation context is refused.  Some software implementations
         * seem to get confused if we don't.
         */

        cond = DUL_MakePresentationCtx(&acceptedContext,
            DUL_SC_ROLE_DEFAULT,
            DUL_SC_ROLE_DEFAULT,
            proposedContext.presentationContextID,
            OFstatic_cast(unsigned char, resultReason),
            proposedContext.abstractSyntax,
            UID_LittleEndianImplicitTransferSyntax,
            NULL);
        if (cond.bad())
            return cond;

        lst = params.DULparams.acceptedPresentationContext;
        if (lst == NULL)
        {
            lst = LST_Create();
            if (lst == NULL)
                return EC_MemoryExhausted;
        }
        LST_Enqueue(&lst, reinterpret_cast<LST_NODE*>(acceptedContext));
        params.DULparams.acceptedPresentationContext = lst;
    }
    return EC_Normal;
}

static void checkConfigurationCompliance(const somi::dicom::Conformance& conformance,
    const somi::dicom::SyntaxConfiguration& config,
    LST_HEAD* proposedTransferSyntax,
    const std::string& abstractSyntax,
    bool& abstractSyntaxDisabled,
    std::string& acceptedTransferSyntax)
{
    if (!proposedTransferSyntax)
        // такого быть не может
        return;

    abstractSyntaxDisabled = false;

    conformance.supported(
        config,
        abstractSyntax,
        [&acceptedTransferSyntax, &proposedTransferSyntax](const auto&, const auto& xfers)
        {
            // проходим по списку запрошенных синтаксисов и формируем список разрешённых с весовыми
            // коэффициентами
            std::vector<std::pair<std::string, int>> acceptedTransferSyntaxes;
            DUL_TRANSFERSYNTAX* propXfer = reinterpret_cast<DUL_TRANSFERSYNTAX*>(LST_Head(&proposedTransferSyntax));
            if (propXfer == NULL)
                return;

            (void) LST_Position(&proposedTransferSyntax, reinterpret_cast<LST_NODE*>(propXfer));
            while (propXfer != NULL)
            {
                std::string propXferUID = propXfer->transferSyntax;
                int w = xfers.weight(propXferUID);
                if (w >= 0)
                {
                    acceptedTransferSyntaxes.emplace_back(std::move(propXferUID), w);
                }

                propXfer = reinterpret_cast<DUL_TRANSFERSYNTAX*>(LST_Next(&proposedTransferSyntax));
            }

            if (acceptedTransferSyntaxes.empty())
                // ни одного разрешённого синтаксиса для данного класса, отказываем
                return;

            // сортируем результат
            std::sort(acceptedTransferSyntaxes.begin(),
                acceptedTransferSyntaxes.end(),
                [](const auto& lhs, const auto& rhs)
                {
                    return lhs.second < rhs.second;
                });

            // выбираем самый приоритетный
            acceptedTransferSyntax = acceptedTransferSyntaxes.front().first;
        },
        [&abstractSyntaxDisabled](const auto&)
        {
            abstractSyntaxDisabled = true;
        });
}

OFCondition SomiAeSOPClassManager::acceptSCURoles(const somi::net::DicomSession& session,
    std::optional<unsigned long> idx_local_device,
    std::optional<unsigned long> idx_remote_device,
    T_ASC_Parameters& params,
    somi::props::AeACLEntry::AccessMode mode,
    [[maybe_unused]] bool acceptUnknownClassesAsStorage) const
{
    DEFINE_LOCAL_LOG(cid_log);
    chainLog(LOCAL_LOG(cid_log));
    LOCAL_LOG(cid_log).addLogMetainfo("CID", std::to_string(session.cid()));

    OFCondition cond = iterateRequestedPresentationContexts(params,
        [&LOCAL_LOG(cid_log), &mode, &idx_local_device, &idx_remote_device](auto& params_, auto& pc) -> bool
        {
            (void) idx_local_device;
            (void) idx_remote_device;

            // пропускаем контексты с чистой SCP ролью
            if (pc.proposedSCRole == DUL_SC_ROLE_SCP)
                return true;

            // DUL PC result поле можно сравнивать используя константы из assoc.h
            // пропускаем контексты в которых уже отказали, продолжаем работать с подтвержденными или еще не проверенными
            if (pc.result != ASC_P_NOTYETNEGOTIATED && pc.result != ASC_P_ACCEPTANCE)
                return true;

            /** у нас 4 источника информации, указаны в порядке их приоритета
             * 1. aeRemoteTable.allowedSyntaxes - из таблицы свойств удалённых устройств, может отсутствовать
             * 2. aeLocalTable.allowedSyntaxes   - из таблицы свойств локальных сервисов, может отсутствовать
             * 3. aeDefaultAllowedTransferSyntaxes      - скаляр глобальной конфигурации, может отсутствовать
             * 4. getSomiDefaultConformanceSCP()        - значения по умолчанию вшитые при сборке, присутствует всегда
             * описание логики работы:
             *  - вычисляем необходимый уровень доступа на основе UID класса и сверяем его с уровнем доступа клиента
             *  - источник списка (А) запрошенных синтаксисов передачи для класса берется из запроса клиента
             *  - список (Б) разрешенных синтаксисов получается из одного из вышеуказанных 4х источников, в порядке приоритета
             *  - проходим по списку А и для каждого синтаксиса берем весовой коэф приоритета согласно списку Б,
             *    убираем те что отсутствуют в Б
             *  - принимаем класс с синтаксисом максимального приоритета, либо отказываем если ни одного нет
             */

            std::string abstractSyntax = pc.abstractSyntax;

            // 1. выясняем допустим ли данный класс по предъявленному режиму доступа
            int required_access_mode = somi::dicom::getClassAccessLevel(
                abstractSyntax, somi::dicom::AccessLevelRead | somi::dicom::AccessLevelWrite);
            bool hasAccess = false;
            switch (mode)
            {
                case somi::props::AeACLEntry::AccessMode::kNoAccess:
                    hasAccess = required_access_mode == 0;
                    break;
                case somi::props::AeACLEntry::AccessMode::kReadOnly:
                    hasAccess = required_access_mode == somi::dicom::AccessLevelRead;
                    break;
                case somi::props::AeACLEntry::AccessMode::kWriteOnly:
                    hasAccess = required_access_mode == somi::dicom::AccessLevelWrite;
                    break;
                case somi::props::AeACLEntry::AccessMode::kReadWrite:
                    hasAccess = true;
                    break;
            }

            if (!hasAccess)
            {
                _somiVLLOG_INFO(cid_log,
                    "Reject abstract syntax %s (required access level is %s)",
                    abstractSyntax.c_str(),
                    somi::dicom::showClassAccessLevel(required_access_mode).c_str());
                return refusePresentationContext(params_, pc, ASC_P_USERREJECTION).good();
            }

            // 2. таблица синтаксисов передачи данных предложенных клиентом расположена в pc.proposedTransferSyntax

            // 3. грузим таблицу разрешенных синтаксисов передачи данных последовательно проверяя каждый из источников
            std::string acceptedTransferSyntax;
            {

#ifndef CLASSES_DISABLE_AES
                if (idx_remote_device.has_value() /* && acceptedTransferSyntax.empty()*/)
                {
                    // проверяем aeRemoteTable.allowedSyntaxes
                    bool abstractSyntaxDisabled = false;
                    if (getAES()->getRemoteAEManager()->getEntry(idx_remote_device.value(),
                            [&pc, &abstractSyntax, &acceptedTransferSyntax, &abstractSyntaxDisabled](
                                [[maybe_unused]] const auto& index, const auto& entry)
                            {
                                checkConfigurationCompliance(somi::dicom::getSomiDefaultConformanceSCP(),
                                    entry.allowedSyntaxes.conf(),
                                    pc.proposedTransferSyntax,
                                    abstractSyntax,
                                    abstractSyntaxDisabled,
                                    acceptedTransferSyntax);
                            }))
                    {
                        if (abstractSyntaxDisabled)
                        {
                            // класс не поддерживается согласно конфигурации, отказываемся
                            _somiVLLOG_DEBUG(cid_log,
                                "Reject abstract syntax %s (due to remote device %s configuration)",
                                abstractSyntax.c_str(),
                                std::to_string(idx_remote_device.value()).c_str());
                            return refusePresentationContext(params_, pc, ASC_P_ABSTRACTSYNTAXNOTSUPPORTED).good();
                        }
                    }
                    else
                    {
                        // удалённое устройство не найдено, отказываемся
                        _somiVLLOG_WARN(cid_log,
                            "Reject abstract syntax %s (failed to get remote device %s configuration)",
                            abstractSyntax.c_str(),
                            std::to_string(idx_remote_device.value()).c_str());
                        return refusePresentationContext(params_, pc, ASC_P_USERREJECTION).good();
                    }
                }
#ifndef AES_ONLY_REMOTES
                if (acceptedTransferSyntax.empty() && idx_local_device.has_value())
                {
                    // проверяем aeLocalTable.allowedSyntaxes
                    bool abstractSyntaxDisabled = false;
                    if (getAES()->getLocalAEManager()->getEntry(idx_local_device.value(),
                            [&pc, &abstractSyntax, &acceptedTransferSyntax, &abstractSyntaxDisabled](
                                [[maybe_unused]] const auto& index, const auto& entry)
                            {
                                checkConfigurationCompliance(somi::dicom::getSomiDefaultConformanceSCP(),
                                    entry.allowedSyntaxes.conf(),
                                    pc.proposedTransferSyntax,
                                    abstractSyntax,
                                    abstractSyntaxDisabled,
                                    acceptedTransferSyntax);
                            }))
                    {
                        if (abstractSyntaxDisabled)
                        {
                            // класс не поддерживается согласно конфигурации, отказываемся
                            _somiVLLOG_DEBUG(cid_log,
                                "Reject abstract syntax %s (due to local service %s configuration)",
                                abstractSyntax.c_str(),
                                std::to_string(idx_local_device.value()).c_str());
                            return refusePresentationContext(params_, pc, ASC_P_ABSTRACTSYNTAXNOTSUPPORTED).good();
                        }
                    }
                    else
                    {
                        // удалённое устройство не найдено, отказываемся
                        _somiVLLOG_WARN(cid_log,
                            "Reject abstract syntax %s (failed to get local service %s configuration)",
                            abstractSyntax.c_str(),
                            std::to_string(idx_local_device.value()).c_str());
                        return refusePresentationContext(params_, pc, ASC_P_USERREJECTION).good();
                    }
                }
#endif
                if (acceptedTransferSyntax.empty())
                {
                    // проверяем scalar.aeDefaultAllowedTransferSyntaxes
                    bool abstractSyntaxDisabled = false;
                    getPropertiesManager()->persistence().get_aeDefaultAllowedTransferSyntaxes().get(
                        [&pc, &abstractSyntax, &acceptedTransferSyntax, &abstractSyntaxDisabled](const auto& scalar)
                        {
                            checkConfigurationCompliance(somi::dicom::getSomiDefaultConformanceSCP(),
                                scalar.aeDefaultAllowedTransferSyntaxes.conf(),
                                pc.proposedTransferSyntax,
                                abstractSyntax,
                                abstractSyntaxDisabled,
                                acceptedTransferSyntax);
                        });

                    if (abstractSyntaxDisabled)
                    {
                        // класс не поддерживается согласно конфигурации, отказываемся
                        _somiVLLOG_DEBUG(cid_log,
                            "Reject abstract syntax %s (due to local service %s configuration)",
                            abstractSyntax.c_str(),
                            std::to_string(idx_local_device.value()).c_str());
                        return refusePresentationContext(params_, pc, ASC_P_ABSTRACTSYNTAXNOTSUPPORTED).good();
                    }
                }
#endif
                // cppcheck-suppress knownConditionTrueFalse
                if (acceptedTransferSyntax.empty())
                {
                    bool abstractSyntaxDisabled = false;
                    checkConfigurationCompliance(somi::dicom::getSomiDefaultConformanceSCP(),
                        {},
                        pc.proposedTransferSyntax,
                        abstractSyntax,
                        abstractSyntaxDisabled,
                        acceptedTransferSyntax);

                    if (abstractSyntaxDisabled)
                    {
                        // класс не поддерживается согласно базовой конфигурации СОМИ, отказываемся
                        _somiVLLOG_DEBUG(
                            cid_log, "Reject abstract syntax %s (disabled by default configuration)", abstractSyntax.c_str());
                        return refusePresentationContext(params_, pc, ASC_P_ABSTRACTSYNTAXNOTSUPPORTED).good();
                    }
                }
            }

            if (acceptedTransferSyntax.empty())
            {
                _somiVLLOG_WARN(cid_log, "Reject abstract syntax %s (no active configuration)", abstractSyntax.c_str());

                return refusePresentationContext(params_, pc, ASC_P_ABSTRACTSYNTAXNOTSUPPORTED).good();
            }

            return acceptPresentationContext(params_, pc, acceptedTransferSyntax.c_str(), pc.proposedSCRole).good();
        });

    return EC_Normal;
}

/** подтвердить допустимые для нас контексты имеющие роль "сервис"
 *  то есть, мы указываем - какие классы и какие данные мы можем и хотим передавать в качестве пользователя на удаленный сервис
 */
OFCondition SomiAeSOPClassManager::acceptSCPRoles([[maybe_unused]] const somi::net::DicomSession& session,
    [[maybe_unused]] std::optional<unsigned long> idx_remote_device,
    // cppcheck-suppress constParameterReference
    [[maybe_unused]] T_ASC_Parameters& params,
    [[maybe_unused]] somi::props::AeACLEntry::AccessMode mode,
    [[maybe_unused]] bool acceptUnknownClassesAsStorage) const
{
    return EC_NotYetImplemented;
}

/** комплексное подтверждение контекстов
 *  смотри описание acceptSCURoles и acceptSCPRoles
 */
OFCondition SomiAeSOPClassManager::acceptAllRoles(const somi::net::DicomSession& session,
    std::optional<unsigned long> idx_local_device,
    std::optional<unsigned long> idx_remote_device,
    T_ASC_Parameters& params,
    somi::props::AeACLEntry::AccessMode mode,
    bool acceptUnknownClassesAsStorage) const
{
    OFCondition cond
        = acceptSCURoles(session, idx_local_device, idx_remote_device, params, mode, acceptUnknownClassesAsStorage);
    if (cond.bad())
        return cond;

    cond = acceptSCPRoles(session, idx_remote_device, params, mode, acceptUnknownClassesAsStorage);

    return cond;
}

OFCondition SomiAeSOPClassManager::createSCUContexts([[maybe_unused]] const somi::net::DicomSession& session,
    [[maybe_unused]] std::optional<unsigned long> idx_remote_device,
    [[maybe_unused]] T_ASC_Parameters& params,
    [[maybe_unused]] T_ASC_PresentationContextID& presentationContextId,
    [[maybe_unused]] const std::unordered_map<std::string, std::unordered_map<std::string, int>>&
        pSOPClassesAndTransferSyntaxes,
    [[maybe_unused]] bool skipUnknownSOPClasses) const
{
    OFCondition cond = EC_Normal;

    // основной функтор который отвечает за создание контекстов в соответствии с переданным списком необходимых
    // классов/синтаксисов и разрешенных конфигурацией
    auto creator = [&cond, &presentationContextId, &params, &pSOPClassesAndTransferSyntaxes, skipUnknownSOPClasses](
                       const auto& base_conf, const auto& ref_conf)
    {
        auto proposedRole = ASC_SC_ROLE_SCU;

        // обход списка необходимых вариантов классов и типов данных
        for (const auto& [SOPClassUID, syntaxes] : pSOPClassesAndTransferSyntaxes)
        {
            // класс поддерживается удаленным устройством ?
            if (!base_conf.supported(ref_conf, SOPClassUID))
                // нет, пропускаем
                // todo: следует проверить является ли класс "известным" и все таки принять дополнительное решение об отправке
                continue;
            // обход списка необходимых типов данных
            for (const auto& [TransferSyntaxUID, dummy_] : syntaxes)
            {
                OFStringView transferSyntaxes[3] = { OFStringView{}, OFStringView{}, OFStringView{} };
                int transferSyntaxCount = 0;

                // первым идет приоритетный синтаксис исходных данных
                if (base_conf.supported(ref_conf, SOPClassUID, TransferSyntaxUID))
                {
                    transferSyntaxes[transferSyntaxCount++] = SOPClassUID.c_str();
                }

                // далее следуют варианты декомпрессированных данных
                // TODO: нужно выяснить а возможна ли вообще декомпрессия данного типа ?
                if (base_conf.supported(ref_conf, SOPClassUID, UID_LittleEndianExplicitTransferSyntax))
                {
                    transferSyntaxes[transferSyntaxCount++] = UID_LittleEndianExplicitTransferSyntax;
                }
                if (base_conf.supported(ref_conf, SOPClassUID, UID_LittleEndianImplicitTransferSyntax))
                {
                    transferSyntaxes[transferSyntaxCount++] = UID_LittleEndianImplicitTransferSyntax;
                }

                if (transferSyntaxCount)
                {
                    cond = ASC_addPresentationContext(
                        &params, presentationContextId, SOPClassUID, transferSyntaxes, transferSyntaxCount, proposedRole);

                    if (cond.bad())
                        return;

                    presentationContextId += 2;
                }
            }
        }
    };

#ifndef CLASSES_DISABLE_AES
    // указан индекс удалённого устройства ?
    if (idx_remote_device.has_value())
    {
        // да, пытаемся получить его конфигурацию а из неё сведения о допустимых классах и синтаксисах
        if (getAES()->getRemoteAEManager()->getEntry(idx_remote_device.value(),
                [&creator]([[maybe_unused]] const auto& index, const auto& entry)
                {
                    creator(somi::dicom::getSomiDefaultConformanceSCU(), entry.preferredSyntaxes);
                }))
            return EC_Normal;
    }

    if (cond.bad())
        return cond;

    getPropertiesManager()->persistence().get_aeDefaultRemotePreferredSyntaxes().get(
        [&creator](const auto& conf)
        {
            creator(somi::dicom::getSomiDefaultConformanceSCU(), conf.aeDefaultRemotePreferredSyntaxes);
        });
#else
    creator(somi::dicom::getSomiDefaultConformanceSCU(), somi::dicom::getSomiDefaultConformanceSCU());
#endif

    return cond;
}

OFCondition SomiAeSOPClassManager::createSCPContexts([[maybe_unused]] const somi::net::DicomSession& session,
    [[maybe_unused]] std::optional<unsigned long> idx_local_device,
    [[maybe_unused]] std::optional<unsigned long> idx_remote_device,
    [[maybe_unused]] T_ASC_Parameters& params,
    [[maybe_unused]] T_ASC_PresentationContextID& presentationContextId,
    [[maybe_unused]] const std::unordered_map<std::string, std::unordered_map<std::string, int>>&
        pSOPClassesAndTransferSyntaxes,
    [[maybe_unused]] bool skipUnknownSOPClasses) const
{
    return EC_NotYetImplemented;
}

bool SomiAeSOPClassManager::isStorageClass(const std::string& SOPClassUID, const E_StorageSOPClassType type) const
{
    const auto it = somi::dicom::UIDMap().find(SOPClassUID);
    if (it == somi::dicom::UIDMap().end())
        return false;
    return (it->second.properties.subType == EUST_Storage) && (it->second.storageType & static_cast<unsigned int>(type)) != 0;
}

bool SomiAeSOPClassManager::getPreferredSyntaxes([[maybe_unused]] std::optional<unsigned long> idx_remote_device,
    const std::string& sopClassUID,
    std::list<E_TransferSyntax>& transferSyntaxes) const
{
#ifndef CLASSES_DISABLE_AES
    if (idx_remote_device.has_value())
    {
        bool found = false;
        if (!getAES()->getRemoteAEManager()->getEntry(idx_remote_device.value(),
                [&sopClassUID, &transferSyntaxes, &found]([[maybe_unused]] const auto& index, const auto& entry)
                {
                    const auto& it = entry.preferredSyntaxes.conf().find(sopClassUID);
                    if (it == entry.preferredSyntaxes.conf().end())
                        return;
                    found = true;
                    if (it->first.enabled())
                    {
                        transferSyntaxes.clear();
                        for (const auto& x : it->second.syntaxes())
                        {
                            if (x.enabled())
                                transferSyntaxes.push_back(x.xferSyn());
                        }
                    }
                }))
            return false;
        if (found)
            return true;
    }
#endif

    return getPreferredSyntaxes(sopClassUID, transferSyntaxes);
}

bool SomiAeSOPClassManager::getPreferredSyntaxes(
    const std::string& sopClassUID, std::list<E_TransferSyntax>& transferSyntaxes) const
{
#ifndef CLASSES_DISABLE_AES
    bool found = false;
    getPropertiesManager()->persistence().get_aeDefaultRemotePreferredSyntaxes().get(
        [&sopClassUID, &transferSyntaxes, &found](const auto& conf)
        {
            const auto& it = conf.aeDefaultRemotePreferredSyntaxes.conf().find(sopClassUID);
            if (it == conf.aeDefaultRemotePreferredSyntaxes.conf().end())
                return;
            found = true;
            if (it->first.enabled())
            {
                transferSyntaxes.clear();
                for (const auto& x : it->second.syntaxes())
                {
                    if (x.enabled())
                        transferSyntaxes.push_back(x.xferSyn());
                }
            }
        });
    if (found)
        return true;
#endif

    const auto& it = somi::dicom::getSomiDefaultConformanceSCU().conf().find(sopClassUID);
    if (it == somi::dicom::getSomiDefaultConformanceSCU().conf().end())
        return false;

    if (it->first.enabled())
    {
        transferSyntaxes.clear();
        for (const auto& x : it->second.syntaxes())
        {
            if (x.enabled())
                transferSyntaxes.push_back(x.xferSyn());
        }
    }

    return true;
}
