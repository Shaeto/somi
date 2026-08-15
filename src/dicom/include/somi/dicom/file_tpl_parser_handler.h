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

#ifndef SOMI_FILE_TPL_PARSER_HANDLER_H
#define SOMI_FILE_TPL_PARSER_HANDLER_H

#include <somi/interface/scripting.h>
#include <somi/dicom/error.h>
#include <somi/stringtemplate/string_template_types.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/dataobj.h>
#include <string>

namespace somi {
namespace lua {
class IInterpreterCreator;
}  // namespace lua
}  // namespace somi

class SomiFileTplParserHandler : public somi::grammar::stringtemplate::ParserProcessHandler, public SomiLogger
{
public:
    SomiFileTplParserHandler(
        const SomiLogger& logger, somi::lua::IInterpreterCreator* scripting, const somi::net::Address& address);

    ~SomiFileTplParserHandler() override;

    virtual OFCondition parserScriptHandler(DcmDataset* dataset, const std::string& script, std::string& response) override;
    virtual OFCondition parserDicomaddrHandler(DcmDataset* dataset,
        const std::unordered_map<std::string, std::string>& attributes,
        const std::string& dicom_path,
        std::string& value) override;
    virtual OFCondition parserFunctionHandler(DcmDataset* dataset,
        const std::unordered_map<std::string, std::string>& attributes,
        const std::string& func_name,
        std::string& value) override;

private:
    somi::lua::IInterpreterCreator* m_scripting;

    const somi::net::Address m_address;

    /**
     * Parse cache lifetime from the raw cache parameter.
     * @param raw_cache_param Raw cache parameter taken from StringTemplateInterpreter.
     * @param lifetime Output of the cache lifetime.
     * @return OFCondition object EC_Normal or error
     */

    OFCondition parseCacheLifetime(const std::string& raw_cache_param, unsigned int& lifetime);
    /**
     * Extract StudyInstanceUID tag value from the dataset and join it with
     * target address to form a memory cache key.
     * @param match MatchObject from which we can take the tag value.
     * @param value_name Name of the cached value name.
     * @param key Output of the key.
     * @return OFCondition object EC_Normal or error
     */
    OFCondition getMemoryCacheKey(const somi::data::object& match, const std::string& value_name, std::string& key);
};

#endif  // SOMI_FILE_TPL_PARSER_HANDLER_H