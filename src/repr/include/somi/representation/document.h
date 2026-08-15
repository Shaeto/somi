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

#ifndef NSSOMI_REPR_DOCUMENT_H
#define NSSOMI_REPR_DOCUMENT_H

#include <somi/representation/base.h>
#include <somi/representation/mimes.h>

#include <unordered_map>
#include <vector>

namespace somi
{
namespace repr
{

class Document
{
public:
    Document()
    {
    }
    virtual ~Document()
    {
    }

    // get number of the document parts
    virtual size_t parts() const = 0;

    // get part writer
    // @return pair of the std::string (content-type) and stream writer
    virtual std::pair<std::string, std::unique_ptr<Writer>> writer(size_t part) = 0;

    // return list of possible representation types
    virtual std::vector<std::pair<std::string, somi::repr::Parameters>> mimeTypes() const = 0;

protected:
private:
};

}
}
#endif