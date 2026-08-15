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