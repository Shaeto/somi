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

#ifndef NSSOMI_INTERFACES_DICOM_SYNTAXES_H
#define NSSOMI_INTERFACES_DICOM_SYNTAXES_H

#include <somi/net/session.h>

#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>

#include <string>
#include <optional>

namespace somi
{
namespace dicom
{

class ISyntaxConfiguration
{
public:
    virtual ~ISyntaxConfiguration() {}

    /**
     * Get the list of preferred transfer syntaxes for the given SOP class and remote destination.
     * @param idx_remote_device remote device configuration entry index, is a source for preffered transfer syntaxes
     * @param sopClassUID SOPClassUID to search for transfer syntaxes
     * @param transferSyntaxes list to receive transfer syntaxes on method return
     * @return true if the SOP class is found, false otherwise
     */
    virtual bool getPreferredSyntaxes(std::optional<unsigned long> idx_remote_device,
        const std::string& sopClassUID,
        std::list<E_TransferSyntax>& transferSyntaxes) const
        = 0;

    /** создать контексты типа "пользователь" согласно конфигурациям классов локального и удалённых устройств
     *  результат есть пересечение настроек устройств
     */
    virtual OFCondition createSCUContexts(const somi::net::DicomSession& session,
        std::optional<unsigned long> idx_remote_device,
        T_ASC_Parameters& params,
        T_ASC_PresentationContextID& pcCurrentId,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
        bool skipUnknownSOPClasses) const
        = 0;

    /** создать контексты типа "сервис" согласно конфигурации удалённого устройства
     */
    virtual OFCondition createSCPContexts(const somi::net::DicomSession& session,
        std::optional<unsigned long> idx_local_device,
        std::optional<unsigned long> idx_remote_device,
        T_ASC_Parameters& params,
        T_ASC_PresentationContextID& pcCurrentId,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
        bool skipUnknownSOPClasses) const
        = 0;
};

}
}
#endif  /// NSSOMI_INTERFACES_DICOM_SYNTAXES_H