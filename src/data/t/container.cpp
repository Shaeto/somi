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
