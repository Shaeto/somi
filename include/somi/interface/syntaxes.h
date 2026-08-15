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
    virtual bool getPreferredSyntaxes(std::optional<unsigned int> idx_remote_device,
        const std::string& sopClassUID,
        std::list<E_TransferSyntax>& transferSyntaxes) const
        = 0;

    /** создать контексты типа "пользователь" согласно конфигурациям классов локального и удалённых устройств
     *  результат есть пересечение настроек устройств
     */
    virtual OFCondition createSCUContexts(const somi::net::DicomSession& session,
        std::optional<unsigned int> idx_remote_device,
        T_ASC_Parameters& params,
        T_ASC_PresentationContextID& pcCurrentId,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
        bool skipUnknownSOPClasses) const
        = 0;

    /** создать контексты типа "сервис" согласно конфигурации удалённого устройства
     */
    virtual OFCondition createSCPContexts(const somi::net::DicomSession& session,
        std::optional<unsigned int> idx_local_device,
        std::optional<unsigned int> idx_remote_device,
        T_ASC_Parameters& params,
        T_ASC_PresentationContextID& pcCurrentId,
        const std::unordered_map<std::string, std::unordered_map<std::string, int>>& pSOPClassesAndTransferSyntaxes,
        bool skipUnknownSOPClasses) const
        = 0;
};

}
}
#endif  /// NSSOMI_INTERFACES_DICOM_SYNTAXES_H