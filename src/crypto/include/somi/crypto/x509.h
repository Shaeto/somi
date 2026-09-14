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

#ifndef NSSOMI_CRYPTO_X509_H
#define NSSOMI_CRYPTO_X509_H

#include <dcmtk/ofstd/ofcond.h>

#include <string>
#include <memory>

// forward declaration
extern "C"
{
    struct x509_st;
    typedef struct x509_st X509;
}

namespace somi
{

namespace crypto
{

namespace x509
{

struct Extension
{
    Extension() : nid(-1), critical(false)
    {
    }

    int nid;
    std::string name;
    std::string value;
    bool critical;
};

/*
 * X.509 certificate class
 */

class Certificate
{
public:
    typedef X509* native_handle_type;

public:
    Certificate();

    Certificate(native_handle_type cert);

    virtual ~Certificate();

    // read certificate from PEM file
    OFCondition readFile(const std::string& cert_file);

    // read certificate from PEM string
    OFCondition readString(const std::string& cert);

    std::unique_ptr<Extension> getExtension(int nid_ext) const;

    void free();

    native_handle_type getNativeHandle() const;

    // быстрый доступ до самых требуемых полей

    // Subject Key Identifier
    std::string skid() const;

private:
    // X.509 certificate
    native_handle_type m_cert;
    // should we free cert in destructor?
    bool m_free_cert;
};

}
}
}
#endif  // NSSOMI_CRYPTO_X509_H