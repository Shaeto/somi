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