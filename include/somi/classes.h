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

#ifndef NSSOMI_AESOPCLASSTABLE_H
#define NSSOMI_AESOPCLASSTABLE_H

#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/assoc.h>

#include <somi/interface/syntaxes.h>
#include <somi/net/session.h>
#include <somi/properties/aeaclentry.h>

#include <somi/logfactory.h>
// #include "somi/conformance.h"

#include <optional>
#include <list>
#include <unordered_map>
#include <unordered_set>

class SomiAeSOPClassManager : public SomiLogger, public somi::dicom::ISyntaxConfiguration
{
public:
    SomiAeSOPClassManager();
    ~SomiAeSOPClassManager() override;

    bool open();

    /** подтвердить допустимые для нас контексты имеющие роль "пользователь"
     *  иначе говоря, мы указываем - какие классы и какие данные наш DICOM сервис может и согласен принять от удаленного
     * пользователя результат является пересечением конфигурации взятых из настроек локального и удалённого устройств
     */
    OFCondition acceptSCURoles(const somi::net::DicomSession& session,
        std::optional<unsigned int> idx_local_device,
        std::optional<unsigned int> idx_remote_device,
        T_ASC_Parameters& params,
        somi::props::AeACLEntry::AccessMode mode,
        bool acceptUnknownClassesAsStorage) const;

    /** подтвердить допустимые для нас контексты имеющие роль "сервис"
     *  то есть, мы указываем - какие классы и какие данные мы можем и хотим передавать в качестве пользователя на удаленный
     * сервис
     */
    OFCondition acceptSCPRoles(const somi::net::DicomSession& session,
        std::optional<unsigned int> idx_remote_device,
        T_ASC_Parameters& params,
        somi::props::AeACLEntry::AccessMode mode,
        bool acceptUnknownClassesAsStorage) const;

    /** комплексное подтверждение контекстов
     *  смотри описание acceptSCURoles и acceptSCPRoles
     */
    OFCondition acceptAllRoles(const somi::net::DicomSession& session,
        std::optional<unsigned int> idx_local_device,
        std::optional<unsigned int> idx_remote_device,
        T_ASC_Parameters& params,
        somi::props::AeACLEntry::AccessMode mode,
        bool acceptUnknownClassesAsStorage) const;

    /** создать контексты типа "пользователь" согласно конфигурациям классов локального и удалённых устройств
     *  результат есть пересечение настроек устройств
     */
    OFCondition createSCUContexts(const somi::net::DicomSession& session,
        std::optional<unsigned int> idx_remote_device,
        T_ASC_Parameters& params,
        T_ASC_PresentationContextID& pcCurrentId,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
        bool skipUnknownSOPClasses) const override;

    /** создать контексты типа "сервис" согласно конфигурации удалённого устройства
     */
    OFCondition createSCPContexts(const somi::net::DicomSession& session,
        std::optional<unsigned int> idx_local_device,
        std::optional<unsigned int> idx_remote_device,
        T_ASC_Parameters& params,
        T_ASC_PresentationContextID& pcCurrentId,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
        bool skipUnknownSOPClasses) const override;

    /** проверка является ли данный UID указателем на класс сохранения данных
     *  по умолчанию учитываются любые классы включая Hanging Protocol, Color Palette Storage SOP
     */
    bool isStorageClass(const std::string& SOPClassUID, const E_StorageSOPClassType type = ESSC_All) const;

    /**
     * Get the list of preferred transfer syntaxes for the given SOP class and remote destination.
     * @param idx_remote_device remote device configuration entry index, is a source for preffered transfer syntaxes
     * @param sopClassUID SOPClassUID to search for transfer syntaxes
     * @param transferSyntaxes list to receive transfer syntaxes on method return
     * @return true if the SOP class is found, false otherwise
     */
    bool getPreferredSyntaxes(std::optional<unsigned int> idx_remote_device,
        const std::string& sopClassUID,
        std::list<E_TransferSyntax>& transferSyntaxes) const override;

    /**
     * Get the list of default preferred transfer syntaxes for the given SOP class
     * @param sopClassUID SOPClassUID to search for transfer syntaxes
     * @param transferSyntaxes list to receive transfer syntaxes on method return
     * @return true if the SOP class is found, false otherwise
     */
    bool getPreferredSyntaxes(const std::string& sopClassUID, std::list<E_TransferSyntax>& transferSyntaxes) const;

protected:
private:
    // признак инициализированности структур класса
    bool m_opened;
};

#endif  // NSSOMI_AESOPCLASSTABLE_H