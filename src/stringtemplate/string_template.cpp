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

#include <sstream>

#include <dcmtk/dcmdata/dcdatset.h>

#include "antlr4-runtime/tree/IterativeParseTreeWalker.h"

#include "StringTemplateLexer.h"
#include "StringTemplateParser.h"
#include "StringTemplateInterpreter.h"

#include <somi/stringtemplate/string_template.h>

namespace somi
{

namespace grammar
{

namespace stringtemplate
{

/*
 * alternative error listener that throw the error message
 */
class ExceptionErrorListener : public antlr4::BaseErrorListener
{
public:
    ExceptionErrorListener(Parser* parser) : m_parser(parser)
    {
    }

    virtual void syntaxError([[maybe_unused]] antlr4::Recognizer* recognizer,
        [[maybe_unused]] antlr4::Token* offendingSymbol,
        size_t line,
        size_t charPositionInLine,
        const std::string& msg,
        std::exception_ptr e) override
    {
        e = nullptr;
        std::ostringstream oss;
        oss << "line: " << line << ":" << charPositionInLine << " " << msg;
        auto error_msg = oss.str();
        m_parser->setError(error_msg);
        throw antlr4::ParseCancellationException(error_msg);
    }

private:
    Parser* m_parser;
};

Parser::Parser(DcmDataset* dataset, ParserProcessHandler* parser_process_handler)
: m_dataset(dataset)
, m_parser_process_handler(parser_process_handler)
{
}

Parser::~Parser()
{
}

bool Parser::parse(const std::string& str)
{
    ExceptionErrorListener listener(this);
    antlr4::ANTLRInputStream input(str);

    // lexer
    StringTemplateLexer lexer(&input);
    lexer.removeErrorListeners();
    lexer.addErrorListener(&listener);

    // tokenizer
    antlr4::CommonTokenStream tokens(&lexer);

    // parser
    StringTemplateParser parser(&tokens);
    parser.removeErrorListeners();
    parser.addErrorListener(&listener);

    try
    {
        // parse the input
        antlr4::tree::ParseTree* tree = parser.start();

        // template interpreter

        Interpreter interpreter(m_dataset, m_parser_process_handler);
        antlr4::tree::IterativeParseTreeWalker walker;
        walker.walk(&interpreter, tree);

        m_result = interpreter.getString();
        m_app_profile = interpreter.getAppProfile();
        return true;
    }
    catch (const antlr4::ParseCancellationException& e)
    {
        // here may be some parser-specific handling code
        m_error = e.what();
        return false;
    }
    catch (const std::exception& e)
    {
        m_error = e.what();
        return false;
    }
}

const std::string& Parser::getResult() const
{
    return m_result;
}

const std::string& Parser::getAppProfile() const
{
    return m_app_profile;
}

void Parser::setError(const std::string& error)
{
    m_error = error;
}

const std::string& Parser::getError() const
{
    return m_error;
}

}
}
}