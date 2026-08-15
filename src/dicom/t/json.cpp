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

#include <somi/tests/test.h>
#include <somi/dicom/dcm2json.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <filesystem>
#include <sstream>
#include <string>

class OFLogger;

extern OFLogger testLogger;

using namespace std::string_literals;

NSTEST(DCM2JSON)
{
    {
        OFCondition cond;
        DcmFileFormat dff;
        cond = dff.loadFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "test1.dcm",
            EXS_Unknown,
            EGL_noChange,
            4096,
            ERM_autoDetect);
        NSCHECK(cond.good());
        somi::dicom::DcmJsonFormat format(false, 1, "http://hello.world?");
        DcmDataset* dset = dff.getDataset();
        NSCHECK(dset);
        std::stringstream output;
        cond = dset->writeJsonExt(output, format, true, false);
        NSCHECK(cond.good());
        std::string res;
        NSCHECK(TESTMAN.readDataFile("dcm2json.json", res));
        NSCHECK(output.str() == res);
    }

    return 0;
}
