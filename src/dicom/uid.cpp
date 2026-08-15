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

#include <somi/dicom/uid/list.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <list>
#include <string>
#include <unordered_map>

namespace somi
{

namespace dicom
{

// функции обращения со свойствами классов известных DICOM UID
// в текущих версиях dcmtk обладают низкой производительностью
// поэтому мы строим свою опорную карту для обращения к таким данным
// делая их копию


class UidMapInitializer
{
public:
    UidMapInitializer()
    {
        for (const auto& uid : somi::dicom::UIDList())
        {
            tUIDMap unm;

            unm.uid = uid;
            unm.name = dcmFindNameOfUID(uid.c_str(), "");
            // временное исправления из за ошибки с uidNameMap_size
            const char* s = dcmFindKeywordOfUID(uid.c_str(), "");
            if (s != nullptr)
                unm.keyword = s;

            if (!dcmGetPropertiesOfUID(uid.c_str(), unm.properties))
                // а что делать ?
                continue;

            unm.storageType = 0;

            if (dcmIsaStorageSOPClassUID(uid.c_str(), ESSC_Patient))
                unm.storageType |= ESSC_Patient;

            if (dcmIsaStorageSOPClassUID(uid.c_str(), ESSC_NonPatient))
                unm.storageType |= ESSC_NonPatient;

            if (dcmIsaStorageSOPClassUID(uid.c_str(), ESSC_Image))
                unm.storageType |= ESSC_Image;

            map.emplace(uid, unm);
        }
    }

    std::unordered_map<std::string, tUIDMap> map;
};

const std::unordered_map<std::string, tUIDMap>& UIDMap()
{
    static const UidMapInitializer uidMapInitializer;

    return uidMapInitializer.map;
}

}
}