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