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

#ifndef NSSOMI_DICOM_UID_LIST_H
#define NSSOMI_DICOM_UID_LIST_H

#include <string>
#include <list>
#include <vector>
#include <unordered_map>

#include <dcmtk/dcmdata/dcuid.h>

namespace somi
{

namespace dicom
{

struct tUIDMap
{
    std::string uid;
    std::string keyword;
    std::string name;
    unsigned int storageType;
    DcmUIDProperties properties;
};

// возвращает список всех известных DICOM UID, медленная функция!
std::list<std::string> UIDList();

// карта свойств всех известных DICOM UID, ключ - UID
const std::unordered_map<std::string, tUIDMap>& UIDMap();

// возвращает ссылку на список синтасисов передачи данных
// используемый по умолчанию сервисами SCU/SCP SOMI
const std::vector<std::string>& DefaultTransferSyntaxes();

// ссылка на список всех синтаксисов передачи данных
const std::vector<std::string>& AllTransferSyntaxes();

}
}
#endif  // NSSOMI_DICOM_UID_LIST_H