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

    virtual void syntaxError(antlr4::Recognizer* recognizer,
        antlr4::Token* offendingSymbol,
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