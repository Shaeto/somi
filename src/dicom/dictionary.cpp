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
