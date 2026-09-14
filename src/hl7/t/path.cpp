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
#include <somi/hl7/path.h>
#include <string>
#include <stdexcept>

NSTEST(HL7PATH)
{
    // default constructor produces an empty path
    {
        somi::hl7::Path p;
        NSCHECK(p.empty());
        NSCHECK(p.toString().empty());
    }

    // empty string path represents the whole message
    {
        somi::hl7::Path p("");
        NSCHECK(p.empty());
        NSCHECK(p.toString().empty());
    }

    // segment number only
    {
        somi::hl7::Path p(1);
        NSCHECK(!p.empty());
        NSCHECK(p.getSegmentNumber().value() == 1);
        NSCHECK(!p.getSegmentName().has_value());
        NSCHECK(!p.getFieldNumber().has_value());
        NSCHECK(p.toString() == "1");
    }

    // segment number with segment name
    {
        somi::hl7::Path p(1, "MSH");
        NSCHECK(p.getSegmentNumber().value() == 1);
        NSCHECK(p.getSegmentName().value() == "MSH");
        NSCHECK(p.toString() == "1-MSH");
    }

    // field with repetition, component and subcomponent
    {
        somi::hl7::Path p(1, "", 3, 2, 1, 4);
        NSCHECK(p.getFieldNumber().value() == 3);
        NSCHECK(p.getRepetitionNumber().value() == 2);
        NSCHECK(p.getComponentNumber().value() == 1);
        NSCHECK(p.getSubComponentNumber().value() == 4);
        NSCHECK(p.toString() == "1-3~2-1-4");
    }

    // group prefixed path
    {
        somi::hl7::Path p({ 2, "OBR" }, 1, "OBX", 5, 1, 3);
        NSCHECK(p.getGroupSegmentNumber().value() == 2);
        NSCHECK(p.getGroupSegmentName().value() == "OBR");
        NSCHECK(p.getSegmentNumber().value() == 1);
        NSCHECK(p.getSegmentName().value() == "OBX");
        NSCHECK(p.getFieldNumber().value() == 5);
        NSCHECK(p.getRepetitionNumber().value() == 1);
        NSCHECK(p.getComponentNumber().value() == 3);
        NSCHECK(p.toString() == "[2-OBR]-1-OBX-5~1-3");
    }

    // parse plain segment number
    {
        somi::hl7::Path p("1");
        NSCHECK(p.getSegmentNumber().value() == 1);
        NSCHECK(p.toString() == "1");
    }

    // parse segment name without number
    {
        somi::hl7::Path p("NK1");
        NSCHECK(p.getSegmentNumber().value() == 1);
        NSCHECK(p.getSegmentName().value() == "NK1");
        NSCHECK(p.toString() == "1-NK1");
    }

    // parse segment name with number
    {
        somi::hl7::Path p("1-NK1");
        NSCHECK(p.getSegmentNumber().value() == 1);
        NSCHECK(p.getSegmentName().value() == "NK1");
        NSCHECK(p.toString() == "1-NK1");
    }

    // parse segment name and field
    {
        somi::hl7::Path p("PID-3");
        NSCHECK(p.getSegmentName().value() == "PID");
        NSCHECK(p.getFieldNumber().value() == 3);
        NSCHECK(p.toString() == "1-PID-3");
    }

    // parse full path with repetition, component and subcomponent
    {
        somi::hl7::Path p("1-PID-3~2-1-4");
        NSCHECK(p.getSegmentName().value() == "PID");
        NSCHECK(p.getFieldNumber().value() == 3);
        NSCHECK(p.getRepetitionNumber().value() == 2);
        NSCHECK(p.getComponentNumber().value() == 1);
        NSCHECK(p.getSubComponentNumber().value() == 4);
        NSCHECK(p.toString() == "1-PID-3~2-1-4");
    }

    // parse group prefixed path
    {
        somi::hl7::Path p("[8-OBR]-4-OBX-5");
        NSCHECK(p.getGroupSegmentNumber().value() == 8);
        NSCHECK(p.getGroupSegmentName().value() == "OBR");
        NSCHECK(p.getSegmentNumber().value() == 4);
        NSCHECK(p.getSegmentName().value() == "OBX");
        NSCHECK(p.getFieldNumber().value() == 5);
        NSCHECK(p.toString() == "[8-OBR]-4-OBX-5");
    }

    // string and tuple constructors must be equivalent
    {
        somi::hl7::Path a("[2-OBR]-2-OBX-5-3");
        somi::hl7::Path b({ 2, "OBR" }, 2, "OBX", 5, 1, 3);
        NSCHECK(a.getSegmentNumber().value() == b.getSegmentNumber().value());
        NSCHECK(a.getFieldNumber().value() == b.getFieldNumber().value());
        NSCHECK(a.getRepetitionNumber().value() == b.getRepetitionNumber().value());
        NSCHECK(a.getComponentNumber().value() == b.getComponentNumber().value());
    }

    // invalid: zero segment number in constructor
    CHECK_THROW(somi::hl7::Path p(0));

    // invalid: segment name must be exactly 3 characters
    CHECK_THROW(somi::hl7::Path p(1, "AB"));

    // invalid: group segment number must not be zero
    CHECK_THROW(somi::hl7::Path p({ 0, "OBR" }, 1));

    // invalid: group segment name must be exactly 3 characters
    CHECK_THROW(somi::hl7::Path p({ 2, "OB" }, 1));

    // invalid: zero segment number in string
    CHECK_THROW(somi::hl7::Path p("0"));

    // invalid: dangling separator
    CHECK_THROW(somi::hl7::Path p("-"));

    // invalid: trailing separator
    CHECK_THROW(somi::hl7::Path p("1-"));

    // invalid: segment name shorter than 3 characters
    CHECK_THROW(somi::hl7::Path p("AB"));

    // invalid: segment name longer than 3 characters
    CHECK_THROW(somi::hl7::Path p("ABCD"));

    // invalid: zero field number
    CHECK_THROW(somi::hl7::Path p("1-PID-0"));

    // invalid: zero repetition number
    CHECK_THROW(somi::hl7::Path p("1-PID-3~0"));

    // invalid: dangling repetition separator
    CHECK_THROW(somi::hl7::Path p("1-PID-3~"));

    // invalid: group without following path
    CHECK_THROW(somi::hl7::Path p("[2-OBR]"));

    // invalid: group with empty path after it
    CHECK_THROW(somi::hl7::Path p("[2-OBR]-"));

    // invalid: group with extra field specification
    CHECK_THROW(somi::hl7::Path p("[2-OBR-3]-1"));

    // invalid: group with non-numeric segment
    CHECK_THROW(somi::hl7::Path p("[2-OBR-X]-1"));

    // invalid: group with zero segment number
    CHECK_THROW(somi::hl7::Path p("[0-OBR]-1"));

    // invalid: empty group specification
    CHECK_THROW(somi::hl7::Path p("[]-1"));

    return 0;
}