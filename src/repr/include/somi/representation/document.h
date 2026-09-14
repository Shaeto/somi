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