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
#include <somi/properties/json_certificatetable.h>
#include <json/writer.h>
#include <openssl/pem.h>
#include <dcmtk/ofstd/ofcond.h>
#include <openssl/types.h>
#include <stdio.h>
#include <somi/properties/certificatetable.h>
#include <filesystem>
#include <exception>
#include <fstream>
#include <functional>
#include <string>

#include "json/value.h"

class OFLogger;

extern OFLogger tpropertiesLogger;

[[maybe_unused]] static X509* readCert(const std::string& cert_file)
{
    FILE* fp = NULL;
    X509* cert = NULL;

    fp = fopen(cert_file.c_str(), "r");
    if (!fp)
    {
        perror("Error opening certificate file\n");
        return nullptr;
    }

    cert = PEM_read_X509(fp, NULL, NULL, NULL);
    if (!cert)
    {
        fprintf(stderr, "Error reading certificate from file.\n");
        fclose(fp);
        return nullptr;
    }

    fclose(fp);

    return cert;
}

static bool readFile(const std::string& file_path, std::string& buffer)
{
    try
    {
        std::ifstream file(file_path, std::ios::binary);
        if (!file.is_open())
            return false;

        std::streamsize file_size;
        file.seekg(0, std::ios::end);
        file_size = file.tellg();
        if (file_size < 0)
            return false;

        file.seekg(0, std::ios::beg);

        buffer.resize(static_cast<size_t>(file_size), '\0');
        file.read(buffer.data(), file_size);

        if (!file)
            return false;
    }
    catch (const std::exception& e)
    {
        return false;
    }
    return true;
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

NSTEST(PROP_CERTIFICATE)
{
    std::string data_folder = "data";

    if (NSARGC() >= 2)
    {
        data_folder = NSARGV(1);
    }

    {
        std::string crt;

        NSCHECK(readFile(data_folder + std::filesystem::path::preferred_separator + "cert001.crt", crt));

        somi::props::CertificateTable table;
        NSCHECK(table
                .add(
                    [&table, &crt]([[maybe_unused]] const auto& index, auto& entry, std::string& creator) -> OFCondition
                    {
                        creator = "tester";
                        entry.uri = crt;
                        return table.create(entry);
                    })
                .good());

        Json::Value t = somi::props::to_json(table, false);

        NSDIAG(toString(t));

        bool cert_found = false;
        std::string req_cert_fp
            = "SHA256:4E:8C:0C:89:CE:58:70:09:1E:71:DB:D6:D1:99:30:B7:4E:37:47:00:8B:77:37:C9:8D:E4:11:09:2A:29:67:BE";

        table.getEach(
            [&cert_found, &req_cert_fp]([[maybe_unused]] const auto& index, const auto& entry) -> bool
            {
                if (entry.fingerprint == req_cert_fp && !entry.hasprivkey)
                {
                    cert_found = true;
                }
                return false;
            });
        NSCHECK(cert_found);
    }

    {
        // auto cert = readCert(data_folder + std::filesystem::path::preferred_separator + "cert001.pem");
        // NSCHECK(cert);
    }

    return 0;
}

NSTEST(CERTIFICATE_AND_PKEY)
{
    std::string data_folder = "data";

    if (NSARGC() >= 2)
    {
        data_folder = NSARGV(1);
    }

    {
        std::string crt, privkey;

        NSCHECK(readFile(data_folder + std::filesystem::path::preferred_separator + "cert001.crt", crt));
        NSCHECK(readFile(data_folder + std::filesystem::path::preferred_separator + "cert001.key", privkey));

        somi::props::CertificateTable table;
        NSCHECK(table
                .add(
                    [&table, &crt, &privkey](
                        [[maybe_unused]] const auto& index, auto& entry, std::string& creator) -> OFCondition
                    {
                        creator = "tester";
                        entry.uri = crt;
                        entry.privkeyuri = privkey;
                        return table.create(entry);
                    })
                .good());

        Json::Value t = somi::props::to_json(table, false);

        NSDIAG(toString(t));

        bool cert_found = false;
        std::string req_cert_fp
            = "SHA256:4E:8C:0C:89:CE:58:70:09:1E:71:DB:D6:D1:99:30:B7:4E:37:47:00:8B:77:37:C9:8D:E4:11:09:2A:29:67:BE";

        table.getEach(
            [&cert_found, &req_cert_fp]([[maybe_unused]] const auto& index, const auto& entry) -> bool
            {
                if (entry.fingerprint == req_cert_fp && entry.hasprivkey)
                {
                    cert_found = true;
                }
                return false;
            });
        NSCHECK(cert_found);
    }

    return 0;
}
