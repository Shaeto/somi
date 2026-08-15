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