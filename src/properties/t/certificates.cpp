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

static X509* readCert(const std::string& cert_file)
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

        file.seekg(0, std::ios::beg);

        buffer.resize(file_size, '\0');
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
                        [&table, &crt](const auto& index, auto& entry, std::string& creator) -> OFCondition
                        {
                            creator = "tester";
                            entry.uri = crt;
                            return table.create(entry);
                        })
                    .good());

        Json::Value t = CertificateTable_to_json(table, false);

        NSDIAG(toString(t));

        bool cert_found = false;
        std::string req_cert_fp
            = "SHA256:4E:8C:0C:89:CE:58:70:09:1E:71:DB:D6:D1:99:30:B7:4E:37:47:00:8B:77:37:C9:8D:E4:11:09:2A:29:67:BE";

        table.getEach(
            [&cert_found, &req_cert_fp](const auto& index, const auto& entry) -> bool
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
                        [&table, &crt, &privkey](const auto& index, auto& entry, std::string& creator) -> OFCondition
                        {
                            creator = "tester";
                            entry.uri = crt;
                            entry.privkeyuri = privkey;
                            return table.create(entry);
                        })
                    .good());

        Json::Value t = CertificateTable_to_json(table, false);

        NSDIAG(toString(t));

        bool cert_found = false;
        std::string req_cert_fp
            = "SHA256:4E:8C:0C:89:CE:58:70:09:1E:71:DB:D6:D1:99:30:B7:4E:37:47:00:8B:77:37:C9:8D:E4:11:09:2A:29:67:BE";

        table.getEach(
            [&cert_found, &req_cert_fp](const auto& index, const auto& entry) -> bool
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
