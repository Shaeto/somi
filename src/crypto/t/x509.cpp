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
#include <somi/crypto/x509.h>
#include <openssl/obj_mac.h>
#include <dcmtk/ofstd/ofcond.h>
#include <filesystem>
#include <exception>
#include <fstream>
#include <memory>
#include <string>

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

NSTEST(CRYPTO_CERTIFICATE)
{
    {
        somi::crypto::x509::Certificate cert;

        NSCHECK(cert.readFile(TESTMAN.dataPath() + std::filesystem::path::preferred_separator + "cert001.crt").good());
        NSCHECK(cert.getNativeHandle() != nullptr);

        NSCHECK(cert.skid() == "12:97:91:62:6D:5D:94:18:4A:C3:AB:5F:03:98:14:31:FD:6E:AE:31");

        std::unique_ptr<somi::crypto::x509::Extension> ext = cert.getExtension(NID_subject_key_identifier);
        NSCHECK(ext.get() && ext->value == "12:97:91:62:6D:5D:94:18:4A:C3:AB:5F:03:98:14:31:FD:6E:AE:31");
    }

    {
        std::string crt;
        NSCHECK(TESTMAN.readDataFile("cert001.crt", crt));

        somi::crypto::x509::Certificate cert;
        NSCHECK(cert.readString(crt).good());
        NSCHECK(cert.getNativeHandle() != nullptr);

        NSCHECK(cert.skid() == "12:97:91:62:6D:5D:94:18:4A:C3:AB:5F:03:98:14:31:FD:6E:AE:31");

        std::unique_ptr<somi::crypto::x509::Extension> ext = cert.getExtension(NID_subject_key_identifier);
        NSCHECK(ext.get() && ext->value == "12:97:91:62:6D:5D:94:18:4A:C3:AB:5F:03:98:14:31:FD:6E:AE:31");
    }

    return 0;
}
