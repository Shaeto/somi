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

#include <ctime>
#include <somi/dataobj.h>
#include "StringTemplateInterpreter.h"

#include <stdarg.h>

namespace somi
{

namespace grammar
{

namespace stringtemplate
{

void Interpreter::enterDicomaddr(StringTemplateParser::DicomaddrContext* /*ctx*/)
{
    m_current_hashpairs.clear();
}

void Interpreter::exitDicomaddr(StringTemplateParser::DicomaddrContext* ctx)
{
    if (m_dataset == nullptr)
    {
        throw InterpreterException("No dataset provided for DICOM element");
    }
    const auto quoted_path = ctx->dicompath()->STRING()->getText();
    const auto current_dicompath = quoted_path.substr(1, quoted_path.length() - 2);
    std::string result;
    auto res = m_parser_process_handler->parserDicomaddrHandler(m_dataset, m_current_hashpairs, current_dicompath, result);
    if (!res.good())
    {
        throw InterpreterException("DICOM element error: " + current_dicompath + ", error: " + res.text());
    }
    m_stack.push(result);
}

void Interpreter::enterFunc([[maybe_unused]] StringTemplateParser::FuncContext* ctx)
{
    m_current_hashpairs.clear();
}

void Interpreter::exitFunc(StringTemplateParser::FuncContext* ctx)
{
    const std::string func = ctx->funcname()->getText();
    std::string result;
    auto cond = m_parser_process_handler->parserFunctionHandler(m_dataset, m_current_hashpairs, func, result);
    if (cond.bad())
    {
        throw InterpreterException("Function [" + func + "] call failed");
    }
    m_stack.push(result);
}

void Interpreter::exitStringConcatenation([[maybe_unused]] StringTemplateParser::StringConcatenationContext* ctx)
{
    std::string op2 = m_stack.top();
    m_stack.pop();

    std::string op1 = m_stack.top();
    m_stack.pop();

    m_stack.push(op1 + op2);
}

void Interpreter::enterString(StringTemplateParser::StringContext* ctx)
{
    std::string s = ctx->STRING()->getText();
    m_stack.push(s.substr(1, s.length() - 2));
}

void Interpreter::enterScript(StringTemplateParser::ScriptContext* ctx)
{
    if (m_dataset == nullptr)
    {
        throw InterpreterException("No dataset provided for Lua script");
    }
    static const std::string b_tag = "<SCRIPT>", e_tag = "</SCRIPT>";
    std::string result;
    auto script
        = ctx->SCRIPT()->getText().substr(b_tag.length(), ctx->SCRIPT()->getText().length() - b_tag.length() - e_tag.length());
    auto cond = m_parser_process_handler->parserScriptHandler(m_dataset, script, result);
    if (cond.bad())
    {
        throw InterpreterException("Script failed: " + std::string(cond.text()));
    }
    m_stack.push(result);
}

void Interpreter::enterHashpair(StringTemplateParser::HashpairContext* ctx)
{
    // string values look like \"value\", integer values look like 123 without '"'
    m_current_hashpairs[ctx->NAME()->getText()] = ctx->pairvalue()->getText();
}

void Interpreter::enterDicomDirExpression(StringTemplateParser::DicomDirExpressionContext* ctx)
{
    if (ctx->dicomdir()->ap_profile()
        && ctx->dicomdir()->ap_profile()->getText().length() > 2 /* 2 means that the text starts with `"` and ends with `"` */)
    {
        size_t len = ctx->dicomdir()->ap_profile()->getText().length();
        m_app_profile = ctx->dicomdir()->ap_profile()->getText().substr(1, len - 2);  // remove the quotes
    }
    else
    {
        m_app_profile.clear();
    }
    m_stack.push("DICOMDIR");
}

}
}
}