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

#include <dcmtk/ofstd/ofglobal.h>
#include <dcmtk/dcmdata/dcdicent.h>
#include <dcmtk/dcmdata/dcdict.h>
#include <somi/dicom/error.h>
#include <somi/dicom/dictionary.h>
#include <somi/utils/strutil.h>
#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/dchashdi.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdlib.h>
#include <somi/error.h>
#include <string>

OFGlobal<bool> deAllowDicomPrivateDictionary(false);

// implemented outside in somidict.cpp
void loadSOMIBuiltinDictionary();

OFCondition SomiLoadDictionaries()
{
    if (!dcmDataDict.isDictionaryLoaded())
    {
        const char* dcmDictPath = getenv("DCMDICTPATH");
        std::string msg;
        somi::strutil::format(msg, 2048, "no data dictionary loaded, check environment variable: %s = [%s], %s",
            DCM_DICT_ENVIRONMENT_VARIABLE,
            dcmDictPath ? dcmDictPath : "",
            DCM_DICT_DEFAULT_PATH);

        return makeOFCondition(OFM_somidicom, ESomiDicomCond_DictionaryNotLoaded, OF_error, msg.c_str());
    }

    DcmDataDictionary& globalDataDict = dcmDataDict.wrlock();

    // cleanup private dictionary
    DcmHashDictIterator itNorm = globalDataDict.normalBegin();

    bool allowPrivate = deAllowDicomPrivateDictionary.get();

    while (itNorm != globalDataDict.normalEnd())
    {
        Uint16 group = (*itNorm)->getGroup();
        if (!allowPrivate && group % 2)
        {
            DcmHashDictIterator itNorm2 = itNorm;
            itNorm2++;

            // remove any non somi private tag (don't know how long we need this workaround, for now some private tags can break
            // router functionality due to difference with some real dicom fields vr)
            globalDataDict.removeEntry((*itNorm)->getKey(), (*itNorm)->getPrivateCreator());
            itNorm = itNorm2;
        }
        else
            itNorm++;
    }
    dcmDataDict.wrunlock();

    // load our private dicom dictionary
    loadSOMIBuiltinDictionary();

    return EC_Normal;
}
