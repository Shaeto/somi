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
#include <somi/hl7/definition.h>
#include <somi/hl7/ack.h>
#include <somi/hl7/message.h>
#include <fstream>
#include <filesystem>
#include <exception>
#include <memory>
#include <string>

class OFLogger;

extern OFLogger thl7Logger;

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

NSTEST(ACK)
{
    {
        auto msg = parseFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "ack001.txt");
        NSCHECK(msg.get());

        somi::hl7::Definition hl7def(*msg);
        somi::hl7::ACK ack(hl7def, *(msg.get()));

        NSCHECK(ack.isValidACK("A01"));
        NSCHECK(ack.isValidACK());
        NSCHECK(hl7def.messageVersion(*msg) == "2.5");
        NSCHECK(hl7def.messageProcessingID(*msg) == "P");
        NSCHECK(hl7def.messageControlID(*msg) == "MSGID12345");
        NSCHECK(hl7def.acceptAcknowledgmentType(*(msg.get())) == "NE");
        NSCHECK(hl7def.applicationAcknowledgmentType(*(msg.get())) == "AL");
        NSCHECK(ack.getAcknowledgmentCode() == "AE");
        NSCHECK(ack.getOrigMessageControlID() == "MSGID12345");
        NSCHECK(ack.getTextMessage() == "Application Error");
        NSCHECK(ack.getErrorCodeAndLocation() == "PID^1^3^1");
        NSCHECK(ack.getErorSeverity() == "E");
        NSCHECK(ack.getErrorDiagnosticInfo() == "Invalid PID-3 value format");
    }

    return 0;
}
