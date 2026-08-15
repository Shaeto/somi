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
#include <somi/properties/json_cryptokeytable.h>
#include <json/writer.h>
#include <openssl/pem.h>
#include <dcmtk/ofstd/ofcond.h>
#include <openssl/types.h>
#include <stdio.h>
#include <somi/properties/cryptokeytable.h>
#include <exception>
#include <functional>
#include <string>

#include "json/value.h"

class OFLogger;

extern OFLogger tpropertiesLogger;

static EVP_PKEY* readPrivateKey(const std::string& key_file)
{
    FILE* fp = NULL;
    EVP_PKEY* key = NULL;

    fp = fopen(key_file.c_str(), "r");
    if (!fp)
    {
        perror("Error opening private key file\n");
        return nullptr;
    }

    key = PEM_read_PrivateKey(fp, NULL, NULL, NULL);
    if (!key)
    {
        fprintf(stderr, "Error reading private key from file.\n");
        fclose(fp);
        return nullptr;
    }

    fclose(fp);

    return key;
}

static std::string toString(const Json::Value& value)
{
    try
    {
        Json::StreamWriterBuilder builder;
        builder.settings_["emitUTF8"] = true;
        builder.settings_["indentation"] = "";
        return Json::writeString(builder, value);
    }
    catch (const std::exception& e)
    {
    }
    return "";
}

NSTEST(CRYPTOKEYS)
{
    {
        std::string key;

        NSCHECK(TESTMAN.readDataFile("cert001.key", key));

        somi::props::CryptoKeyTable table;
        NSCHECK(table
                    .add(
                        [&table, &key](const auto& index, auto& entry, std::string& creator) -> OFCondition
                        {
                            creator = "tester";
                            entry.uri = key;
                            return table.create(entry);
                        })
                    .good());

        Json::Value t = CryptoKeyTable_to_json(table, false);

        NSDIAG(toString(t));
    }

    {
        // auto cert = readCert(data_folder + std::filesystem::path::preferred_separator + "cert001.pem");
        // NSCHECK(cert);
    }

    return 0;
}
