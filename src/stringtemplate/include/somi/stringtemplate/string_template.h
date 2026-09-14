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

#ifndef NSSOMI_STRING_TEMPLATE_H
#define NSSOMI_STRING_TEMPLATE_H

#include <string>
#include <functional>

#include <somi/dataobj.h>
#include <somi/stringtemplate/string_template_types.h>

namespace somi
{

namespace grammar
{

namespace stringtemplate
{

class Parser
{
public:
    Parser(DcmDataset* dataset, ParserProcessHandler* parser_process_handler);
    ~Parser();
    bool parse(const std::string& str);
    const std::string& getResult() const;
    const std::string& getAppProfile() const;
    void setError(const std::string& error);
    const std::string& getError() const;

private:
    std::string m_error;
    std::string m_result;
    std::string m_app_profile;
    DcmDataset* m_dataset;
    ParserProcessHandler* m_parser_process_handler;
};

}
}
}
#endif