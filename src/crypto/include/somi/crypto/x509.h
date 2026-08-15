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