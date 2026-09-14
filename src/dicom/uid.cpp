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