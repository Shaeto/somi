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
#include <somi/hl7/message.h>
#include <string.h>
#include <somi/hl7/path.h>
#include <fstream>
#include <filesystem>
#include <exception>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "json/reader.h"
#include "json/value.h"
#include "json/writer.h"

class OFLogger;

extern OFLogger thl7Logger;

static bool compareDataWithFile(const std::string& file_path, const std::string& data)
{
    try
    {
        std::ifstream file(file_path, std::ios::binary);
        if (!file.is_open())
            return false;

        std::streamsize file_size;
        file.seekg(0, std::ios::end);
        file_size = file.tellg();
        if (file_size < 0 || static_cast<size_t>(file_size) != data.length())
            return false;

        file.seekg(0, std::ios::beg);

        std::vector<char> buffer(static_cast<size_t>(file_size));
        file.read(buffer.data(), file_size);

        if (!file)
            return false;

        if (memcmp(data.data(), buffer.data(), static_cast<size_t>(file_size)))
            return false;
    }
    catch (const std::exception& e)
    {
        return false;
    }
    return true;
}

static std::unique_ptr<somi::hl7::Message> parseFile(const std::string& file_path)
{
    try
    {
        std::ifstream inputFile(file_path, std::ios::binary);
        if (!inputFile.is_open())
            return nullptr;

        return std::make_unique<somi::hl7::Message>(inputFile);
    }
    catch (const std::exception& e)
    {
    }
    return nullptr;
}

[[maybe_unused]] static bool writeFile(const somi::hl7::Message& msg, const std::string& file_path)
{
    try
    {
        std::ofstream file(file_path, std::ios::binary);
        if (!file.is_open())
            return false;

        file << msg.toString();
        if (!file)
            return false;
    }
    catch (const std::exception& e)
    {
        return false;
    }
    return true;
}

[[maybe_unused]] static bool writeJson(const somi::hl7::Message& msg, const std::string& file_path)
{
    try
    {
        std::ofstream file(file_path, std::ios::binary);
        if (!file.is_open())
            return false;

        Json::StreamWriterBuilder builder;
        // builder.settings_["emitUTF8"] = true;
        builder.settings_["indentation"] = "";
        file << Json::writeString(builder, msg.encode("UNICODE UTF-8").toJson());
    }
    catch (const std::exception& e)
    {
    }
    return true;
}

[[maybe_unused]] static std::unique_ptr<somi::hl7::Message> readJson(const std::string& file_path)
{
    try
    {
        std::ifstream file(file_path, std::ios::binary);
        if (!file.is_open())
            return nullptr;

        Json::CharReaderBuilder builder;
        std::string errs;

        Json::Value parsedValue;
        bool parsingSuccessful = Json::parseFromStream(builder, file, &parsedValue, &errs);
        if (!parsingSuccessful)
            return nullptr;

        return std::make_unique<somi::hl7::Message>(parsedValue);
    }
    catch (const std::exception& e)
    {
    }
    return nullptr;
}

NSTEST(ACCESS)
{
    {
        auto msg = parseFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "msg001.txt");
        NSCHECK(msg.get());
        NSCHECK(msg->size() == 3);

        NSCHECK(msg->getMessageCode() == "ORU");
        NSCHECK(msg->getTriggerEvent() == "R01");

        NSCHECK(msg->get(0).size() == 16);
        NSCHECK(msg->exists(somi::hl7::Path("1-MSH-16")));
        NSCHECK(!msg->exists(somi::hl7::Path("1-MSH-17")));
        NSCHECK(msg->exists(somi::hl7::Path("1-MSH-9~1")));
        NSCHECK(!msg->exists(somi::hl7::Path("1-MSH-9~2")));
        NSCHECK(msg->exists(somi::hl7::Path("1-MSH-9~1-1")));
        NSCHECK(msg->exists(somi::hl7::Path("1-MSH-9~1-2")));
        NSCHECK(!msg->exists(somi::hl7::Path("1-MSH-9~1-3")));
        NSCHECK(msg->toString(somi::hl7::Path(1))
            == R"(MSH|^~\&||GA0000||VAERS PROCESSOR|20010331||ORU^R01|20010422GA03|T|2.3.1|||AL|)");
        NSCHECK(msg->toString(somi::hl7::Path("1"))
            == R"(MSH|^~\&||GA0000||VAERS PROCESSOR|20010331||ORU^R01|20010422GA03|T|2.3.1|||AL|)");
        NSCHECK(msg->toString(somi::hl7::Path("MSH"))
            == R"(MSH|^~\&||GA0000||VAERS PROCESSOR|20010331||ORU^R01|20010422GA03|T|2.3.1|||AL|)");
        NSCHECK(msg->toString(somi::hl7::MessageConfig(0x0d, '*', '@', '%', '$', '|'), somi::hl7::Path(1))
            == R"(MSH*%@|$**GA0000**VAERS PROCESSOR*20010331**ORU%R01*20010422GA03*T*2.3.1***AL*)");
        NSCHECK(msg->toString(somi::hl7::Path(1, "MSH", 1)) == "|");
        NSCHECK(msg->toString(somi::hl7::Path("MSH-1")) == "|");
        NSCHECK(msg->toString(somi::hl7::Path(1, "MSH", 2)) == R"(^~\&)");
        NSCHECK(msg->toString(somi::hl7::Path("1-MSH-2")) == R"(^~\&)");
        NSCHECK(msg->toString(somi::hl7::Path(1, "MSH", 9)) == "ORU^R01");
        NSCHECK(msg->toString(somi::hl7::Path(1, "MSH", 9, 1, 1)) == "ORU");
        NSCHECK(msg->toString(somi::hl7::Path("1-MSH-9-1")) == "ORU");
        NSCHECK(msg->toString(somi::hl7::Path(1, "MSH", 9, 1, 2)) == "R01");
        NSCHECK(msg->toString(somi::hl7::Path("1-MSH-9-2")) == "R01");

        NSCHECK(msg->get(1).size() == 14);
        NSCHECK(msg->toString(somi::hl7::Path(2))
            == "PID|||1234^^^^SR~1234-12^^^^LR~00725^^^^MR||Doe^John^Fitzgerald^JR^^^L||20001007|M||2106-3^White^HL70005|123 Peachtree St^APT 3B^Atlanta^GA^30210^^M^^GA067||(678) 555-1212^^PRN|");
        NSCHECK(msg->toString(somi::hl7::Path("2"))
            == "PID|||1234^^^^SR~1234-12^^^^LR~00725^^^^MR||Doe^John^Fitzgerald^JR^^^L||20001007|M||2106-3^White^HL70005|123 Peachtree St^APT 3B^Atlanta^GA^30210^^M^^GA067||(678) 555-1212^^PRN|");
        NSCHECK(msg->toString(somi::hl7::Path("1-PID"))
            == "PID|||1234^^^^SR~1234-12^^^^LR~00725^^^^MR||Doe^John^Fitzgerald^JR^^^L||20001007|M||2106-3^White^HL70005|123 Peachtree St^APT 3B^Atlanta^GA^30210^^M^^GA067||(678) 555-1212^^PRN|");
        NSCHECK(msg->toString(somi::hl7::Path("1-PID-3~1")) == "1234^^^^SR");
        NSCHECK(msg->toString(somi::hl7::Path("1-PID-3~2")) == "1234-12^^^^LR");
        NSCHECK(msg->toString(somi::hl7::Path("1-PID-3~3")) == "00725^^^^MR");

        NSCHECK(msg->get(2).size() == 4);
        NSCHECK(msg->toString(somi::hl7::Path(1, "NK1", 4)) == "123^Ann Arbor^MI^99999^USA^B");
        NSCHECK(msg->toString(somi::hl7::Path(1, "NK1", 4)) == "123^Ann Arbor^MI^99999^USA^B");
        NSCHECK(msg->toString(somi::hl7::Path(1, "NK1", 4, 1)) == "123^Ann Arbor^MI^99999^USA^B");
        NSCHECK(msg->toString(somi::hl7::Path(1, "NK1", 4, 1, 1)) == "123");
        NSCHECK(msg->toString(somi::hl7::Path(1, "NK1", 4, 1, 2)) == "Ann Arbor");
        NSCHECK(msg->toString(somi::hl7::Path(1, "NK1", 4, 1, 3)) == "MI");
        NSCHECK(msg->toString(somi::hl7::Path(1, "NK1", 4, 1, 4)) == "99999");
        NSCHECK(msg->toString(somi::hl7::Path(1, "NK1", 4, 1, 5)) == "USA");
        NSCHECK(msg->toString(somi::hl7::Path(1, "NK1", 4, 1, 6)) == "B");
        NSCHECK(msg->toString(somi::hl7::Path("1-NK1-4-6")) == "B");
    }

    {
        auto msg = parseFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "msg002.txt");
        NSCHECK(msg.get());
        NSCHECK(msg->size() == 60);
        NSCHECK(msg->toString(somi::hl7::Path({ 2, "OBR" }, 2, "OBX", 5, 1, 3)) == "MVX");
        NSCHECK(msg->toString(somi::hl7::Path("[2-OBR]-2-OBX-5-3")) == "MVX");
        NSCHECK(msg->toString(somi::hl7::Path({ 3, "OBR" }, 1, "", 4))
            == "30961-7^Any other vaccinations within 4 weeks prior to the date listed in #10");
        NSCHECK(msg->toString(somi::hl7::Path("[3-OBR]-1-4"))
            == "30961-7^Any other vaccinations within 4 weeks prior to the date listed in #10");
        NSCHECK(msg->toString(somi::hl7::Path("[8-OBR]-4-OBX-5")) == "IN^Initial^NIP010");
        NSCHECK(msg->toString(somi::hl7::Path({ 8, "OBR" }, 4, "OBX", 5)) == "IN^Initial^NIP010");
        NSCHECK(msg->exists(somi::hl7::Path({ 8, "OBR" }, 5)));
        NSCHECK(!msg->exists(somi::hl7::Path({ 8, "OBR" }, 5, "OBX")));
    }

    return 0;
}

NSTEST(REMOVE)
{
    {
        auto msg = parseFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "msg001.txt");
        NSCHECK(msg.get());
        NSCHECK(msg->size() == 3);
        NSCHECK(msg->exists(somi::hl7::Path("1-MSH")));
        NSCHECK(msg->exists(somi::hl7::Path("1-PID")));
        NSCHECK(msg->exists(somi::hl7::Path("1-NK1")));
        NSCHECK(msg->remove(somi::hl7::Path("1-PID")));
        NSCHECK(msg->exists(somi::hl7::Path("1-MSH")));
        NSCHECK(!msg->exists(somi::hl7::Path("1-PID")));
        NSCHECK(msg->exists(somi::hl7::Path("1-NK1")));
    }

    {
        auto msg = parseFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "msg001.txt");
        NSCHECK(msg.get());
        NSCHECK(msg->size() == 3);
        NSCHECK(msg->exists(somi::hl7::Path("1-PID-3~2-5")));
        NSCHECK(msg->remove(somi::hl7::Path("1-PID-3~2-5")));
        NSCHECK(!msg->exists(somi::hl7::Path("1-PID-3~2-5")));
        NSCHECK(msg->toString(somi::hl7::Path("1-PID-3~2")) == "1234-12^^^");
    }

    return 0;
}

NSTEST(SET)
{
    {
        auto msg = std::make_unique<somi::hl7::Message>();
        msg->set(somi::hl7::Path("MSH-3-1"), "SOMI");
        msg->set(somi::hl7::Path("MSH-3-2"), "00000001");
        msg->set(somi::hl7::Path("MSH-3-3"), "TEST ID");

        NSCHECK(msg->get(somi::hl7::Path("MSH")).size() == 3);
        NSCHECK(msg->toString(somi::hl7::Path("MSH-3")) == "SOMI^00000001^TEST ID");

        // groups
        msg->set(somi::hl7::Path("[1-OBR]-1-OBR-1"), "1");
        msg->set(somi::hl7::Path("[2-OBR]-1-OBR-1"), "2");
        msg->set(somi::hl7::Path("[3-OBR]-1-OBR"),
            "OBR|1|2156286||MRSHLR-C^MR Shoulder right wo/contrast|||||||||R/O RCT VS TENDONITIS|||TBU^BUTLER JR. MD^THOMAS^E^^^||");
        msg->set(somi::hl7::Path("[1-OBR]-1-OBR-4-1-1"), "ID1");
        msg->set(somi::hl7::Path("[1-OBR]-1-OBR-4-1-2"), "ID2");
        msg->set(somi::hl7::Path("[1-OBR]-1-OBR-4-2"), "Lorem ipsum dolor sit amet, consectetur adipiscing elit.");
        msg->set(somi::hl7::Path("[1-OBR]-1-OBX-1"), "1");
        msg->set(somi::hl7::Path("[1-OBR]-2-OBX-1"), "2");
        msg->set(somi::hl7::Path("[1-OBR]-3-OBX-1"), "3");
        msg->set(somi::hl7::Path("[1-OBR]-4-OBX-1"), "4");
        msg->set(somi::hl7::Path("[1-OBR]-1-OBX-2"), "FT");
        msg->set(somi::hl7::Path("[1-OBR]-2-OBX-2"), "FT");
        msg->set(somi::hl7::Path("[1-OBR]-3-OBX-2"), "FT");
        msg->set(somi::hl7::Path("[1-OBR]-4-OBX-2"), "FT");
        msg->set(somi::hl7::Path("[1-OBR]-1-OBX-3"), "30964-1^Other medications^LN");
        msg->set(somi::hl7::Path("[1-OBR]-2-OBX-3"), "30964-2^Other medications^LN");
        msg->set(somi::hl7::Path("[1-OBR]-3-OBX-3"), "30964-3^Other medications^LN");
        msg->set(somi::hl7::Path("[1-OBR]-4-OBX-3"), "30964-4^Other medications^LN");
        NSCHECK(msg->toString(somi::hl7::Path("[1-OBR]-3-OBX-3-1")) == "30964-3");
        NSCHECK(msg->toString(somi::hl7::Path("[1-OBR]-3-OBX-3-2")) == "Other medications");

        msg->set(somi::hl7::Path({ 2, "OBR" }, 1, "OBX", 1), "1");
        msg->set(somi::hl7::Path("[2-OBR]-1-OBX-3"), "123456^Physician ID^UPIN");
        msg->set(somi::hl7::Path("[2-OBR]-1-OBX-3-9"), "Pellentesque mi elit.");

        msg->set(somi::hl7::Path("5-OBX-3-12"), "C4");

        // это использовалось при подготовке проверочного файла
        // writeFile(*msg, data_folder + std::filesystem::path::preferred_separator + "001_out.txt");
        NSCHECK(compareDataWithFile(
            TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "001_out.txt", msg->toString()));
    }

    return 0;
}

NSTEST(INSERT)
{
    {
        auto msg = std::make_unique<somi::hl7::Message>();

        NSCHECK(msg->set(somi::hl7::Path("MSH-3-1"), "SOMI"));
        NSCHECK(msg->set(somi::hl7::Path("MSH-3-2"), "00000001"));
        NSCHECK(msg->set(somi::hl7::Path("MSH-3-3"), "TEST ID"));
        NSCHECK(msg->set(somi::hl7::Path("MSH-9"), "ADT^A01"));

        NSCHECK(msg->set(somi::hl7::Path("1-NK1"), "NK1|1|JONES^BARBARA^K|WIFE||||||NK^NEXT OF KIN"));
        NSCHECK(msg->insert(somi::hl7::Path("1-NK1"),
            "PID||0493575^^^2^ID1|454721||DOE^JOHN^^^^|DOE^JOHN^^^^|19480203|M||B|254 MYSTREET AVE^^MYTOWN^OH^44123^USA||(216)123-4567|||M|NON|400003403~1129086|"));

        NSCHECK(msg->insert(somi::hl7::Path("1-PID-5-2"), "INSERTED"));
        NSCHECK(msg->insert(somi::hl7::Path("1-NK1-2~1"), "JOE^BARB^S"));

        // NSDIAG(msg->toString());

        // это использовалось при подготовке проверочного файла
        // writeFile(*msg, data_folder + std::filesystem::path::preferred_separator + "002_out.txt");
        NSCHECK(compareDataWithFile(
            TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "002_out.txt", msg->toString()));
    }

    // insert into group
    {
        auto msg = parseFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "msg002.txt");
        NSCHECK(msg.get());
        NSCHECK(msg->size() == 60);

        NSCHECK(msg->insert(somi::hl7::Path("[6-OBR]-2-OBX"), "OBX|2|FT|30970-2^Not for children 6 and above^LN|"));

        // NSDIAG(msg->toString());

        // это использовалось при подготовке проверочного файла
        // writeFile(*msg, data_folder + std::filesystem::path::preferred_separator + "003_out.txt");
        NSCHECK(compareDataWithFile(
            TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "003_out.txt", msg->toString()));
    }

    return 0;
}
