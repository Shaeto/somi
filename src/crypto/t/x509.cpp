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
#include <somi/crypto/x509.h>
#include <openssl/obj_mac.h>
#include <dcmtk/ofstd/ofcond.h>
#include <filesystem>
#include <exception>
#include <fstream>
#include <memory>
#include <string>

[[maybe_unused]] static bool readFile(const std::string& file_path, std::string& buffer)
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
