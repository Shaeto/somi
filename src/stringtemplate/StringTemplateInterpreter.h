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

#ifndef NS_STRING_TEMPLATE_INTERPRETER_H
#define NS_STRING_TEMPLATE_INTERPRETER_H

#include <string>
#include <stack>
#include <stdexcept>
#include <somi/stringtemplate/string_template_types.h>
#include "StringTemplateBaseListener.h"

class DcmDataset;

namespace somi
{

namespace grammar
{

namespace stringtemplate
{

class InterpreterException : public std::runtime_error
{
public:
    InterpreterException(const std::string& msg) : std::runtime_error(msg)
    {
    }
};

class Interpreter : public StringTemplateBaseListener
{
public:
    Interpreter(DcmDataset* dataset, ParserProcessHandler* parser_process_handler)
    : m_dataset(dataset)
    , m_parser_process_handler(parser_process_handler){};

    virtual void enterDicomaddr(StringTemplateParser::DicomaddrContext* /*ctx*/) override;
    virtual void exitDicomaddr(StringTemplateParser::DicomaddrContext* /*ctx*/) override;

    virtual void enterFunc(StringTemplateParser::FuncContext* /*ctx*/) override;
    virtual void exitFunc(StringTemplateParser::FuncContext* /*ctx*/) override;

    virtual void enterString(StringTemplateParser::StringContext* /*ctx*/) override;

    virtual void enterScript(StringTemplateParser::ScriptContext* /*ctx*/) override;

    virtual void exitStringConcatenation(StringTemplateParser::StringConcatenationContext* /*ctx*/) override;

    virtual void enterHashpair(StringTemplateParser::HashpairContext* /*ctx*/) override;

    virtual void enterDicomDirExpression(StringTemplateParser::DicomDirExpressionContext* /*ctx*/) override;

    const std::string& getString() const
    {
        return m_stack.top();
    }

    const std::string& getAppProfile() const
    {
        return m_app_profile;
    }

private:
    std::stack<std::string> m_stack;
    std::unordered_map<std::string, std::string> m_current_hashpairs;
    std::string m_app_profile;
    DcmDataset* m_dataset;
    ParserProcessHandler* m_parser_process_handler;
};

}
}
}
#endif
