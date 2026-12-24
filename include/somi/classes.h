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
        std::optional<unsigned long> idx_local_device,
        std::optional<unsigned long> idx_remote_device,
        T_ASC_Parameters& params,
        somi::props::AeACLEntry::AccessMode mode,
        bool acceptUnknownClassesAsStorage) const;

    /** подтвердить допустимые для нас контексты имеющие роль "сервис"
     *  то есть, мы указываем - какие классы и какие данные мы можем и хотим передавать в качестве пользователя на удаленный
     * сервис
     */
    OFCondition acceptSCPRoles(const somi::net::DicomSession& session,
        std::optional<unsigned long> idx_remote_device,
        T_ASC_Parameters& params,
        somi::props::AeACLEntry::AccessMode mode,
        bool acceptUnknownClassesAsStorage) const;

    /** комплексное подтверждение контекстов
     *  смотри описание acceptSCURoles и acceptSCPRoles
     */
    OFCondition acceptAllRoles(const somi::net::DicomSession& session,
        std::optional<unsigned long> idx_local_device,
        std::optional<unsigned long> idx_remote_device,
        T_ASC_Parameters& params,
        somi::props::AeACLEntry::AccessMode mode,
        bool acceptUnknownClassesAsStorage) const;

    /** создать контексты типа "пользователь" согласно конфигурациям классов локального и удалённых устройств
     *  результат есть пересечение настроек устройств
     */
    OFCondition createSCUContexts(const somi::net::DicomSession& session,
        std::optional<unsigned long> idx_remote_device,
        T_ASC_Parameters& params,
        T_ASC_PresentationContextID& presentationContextId,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
        bool skipUnknownSOPClasses) const override;

    /** создать контексты типа "сервис" согласно конфигурации удалённого устройства
     */
    OFCondition createSCPContexts(const somi::net::DicomSession& session,
        std::optional<unsigned long> idx_local_device,
        std::optional<unsigned long> idx_remote_device,
        T_ASC_Parameters& params,
        T_ASC_PresentationContextID& presentationContextId,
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
    bool getPreferredSyntaxes(std::optional<unsigned long> idx_remote_device,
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