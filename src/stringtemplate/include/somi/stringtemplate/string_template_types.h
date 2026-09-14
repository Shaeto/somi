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

#ifndef NSSOMI_STRING_TEMPLATE_TYPES_H
#define NSSOMI_STRING_TEMPLATE_TYPES_H

#include <functional>
#include <unordered_map>
#include <dcmtk/ofstd/ofcond.h>

#include <somi/dataobj.h>

namespace somi
{

namespace grammar
{

namespace stringtemplate
{

class ParserProcessHandler
{
public:
    virtual ~ParserProcessHandler() = default;

    virtual OFCondition parserScriptHandler(DcmDataset* dataset, const std::string& script, std::string& response) = 0;

    virtual OFCondition parserDicomaddrHandler(DcmDataset* dataset,
        const std::unordered_map<std::string, std::string>& attributes,
        const std::string& dicom_path,
        std::string& value)
        = 0;

    virtual OFCondition parserFunctionHandler(DcmDataset* dataset,
        const std::unordered_map<std::string, std::string>& attributes,
        const std::string& func_name,
        std::string& value)
        = 0;
};

}
}
}
#endif