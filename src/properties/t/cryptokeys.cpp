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

[[maybe_unused]] static EVP_PKEY* readPrivateKey(const std::string& key_file)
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
                    [&table, &key]([[maybe_unused]] const auto& index, auto& entry, std::string& creator) -> OFCondition
                    {
                        creator = "tester";
                        entry.uri = key;
                        return table.create(entry);
                    })
                .good());

        Json::Value t = somi::props::to_json(table, false);

        NSDIAG(toString(t));
    }

    {
        // auto cert = readCert(data_folder + std::filesystem::path::preferred_separator + "cert001.pem");
        // NSCHECK(cert);
    }

    return 0;
}
