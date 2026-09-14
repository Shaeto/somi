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
