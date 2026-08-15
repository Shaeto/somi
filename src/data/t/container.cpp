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
#include <somi/dataobj.h>
#include <somi/data/container.h>
#include <somi/hl7/message.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/hl7/path.h>
#include <memory>
#include <string>
#include <utility>

class OFLogger;

extern OFLogger ttestLogger;

NSTEST(CONTAINER)
{
    // DICOM полное владение
    {
        std::unique_ptr<somi::data::object> dobj
            = std::make_unique<somi::data::object>(new DcmDataset(), nullptr, nullptr, true);
        dobj->setElement(DCM_PatientName, 0, "Bender^Bending^Rodriguez");
        somi::data::AutomationContainer data;
        NSCHECK(data.insert(std::move(dobj), "dicom", 0).good());
        NSCHECK(data.toString(true) == TESTMAN.readDataFile("001_exp.dat"));
    }

    // DICOM по указателю
    {
        somi::data::object dobj(new DcmDataset(), nullptr, nullptr, true);
        dobj.setElement(DCM_PatientName, 0, "Bender^Bending^Rodriguez");
        somi::data::AutomationContainer data;
        NSCHECK(data.insert(&dobj, "dicom", 0).good());
        NSCHECK(data.toString(true) == TESTMAN.readDataFile("001_exp.dat"));
    }

    // HL7 MESSAGE полное владение
    {
        std::unique_ptr<somi::hl7::Message> msg = std::make_unique<somi::hl7::Message>();
        msg->set(somi::hl7::Path("1-PID-5"), "Bender^Bending^Rodriguez");
        somi::data::AutomationContainer data;
        NSCHECK(data.insert(std::move(msg), "hl7", 0).good());
        NSCHECK(data.toString(true) == TESTMAN.readDataFile("002_exp.dat"));
    }

    // HL7 MESSAGE по указателю
    {
        somi::hl7::Message msg;
        msg.set(somi::hl7::Path("1-PID-5"), "Bender^Bending^Rodriguez");
        somi::data::AutomationContainer data;
        NSCHECK(data.insert(&msg, "hl7", 0).good());
        NSCHECK(data.toString(true) == TESTMAN.readDataFile("002_exp.dat"));
    }

    return 0;
}
