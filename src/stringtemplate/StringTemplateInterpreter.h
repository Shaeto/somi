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
