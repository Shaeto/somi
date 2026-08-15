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

#ifndef NSSOMI_DOCUMENTS_URN_H
#define NSSOMI_DOCUMENTS_URN_H

// the documents URN prefixes (don't forget a trailing ":" symbol)
// follow RFC 8141

#include <string>
#include <string_view>
#include <vector>

namespace somi
{

namespace document
{

namespace URN
{

using namespace std::literals::string_view_literals;

// general document
constexpr std::string_view Document = "urn:somi:document:"sv;

// workflow documents
constexpr std::string_view WorkflowAlgorithm = "urn:somi:workflow:exec:alg:"sv;
constexpr std::string_view WorkflowBlock = "urn:somi:workflow:exec:block:"sv;

// data tables (formely known as user defined tables = UDT)
constexpr std::string_view DataTable = "urn:somi:datatable:"sv;

// code of the lua script
constexpr std::string_view LuaCode = "urn:somi:script:lua:"sv;

// script execution response
constexpr std::string_view ScriptExecResponse = "urn:somi:script:response:"sv;

// DICOM PART10 document
constexpr std::string_view DicomPart10 = "urn:somi:dicom:part10:"sv;

// HL7 message document
constexpr std::string_view HL7Message = "urn:somi:hl7:message:"sv;

// automation data container
constexpr std::string_view AutomationData = "urn:somi:automation:data:"sv;

// automation documents folder
constexpr std::string_view AutomationFolder = "urn:somi:automation:folder:"sv;

// automation context
constexpr std::string_view AutomationContext = "urn:somi:automation:context:"sv;

// a general JSON document
constexpr std::string_view JSON = "urn:somi:json:"sv;

// a single string document
constexpr std::string_view String = "urn:somi:string:"sv;

// a single integer document
constexpr std::string_view Integer = "urn:somi:int:"sv;

// applicaton standard output
constexpr std::string_view Stdout = "urn:somi:stdout:"sv;

// checks document urn matches some pattern (see above)
bool matches(std::string_view base_urn, std::string_view doc_urn);

// collects URN parts (urn part is a set of chars between ':') located after base_urn, also calls matches(...)
std::vector<std::string> parts(std::string_view base_urn, std::string_view doc_urn);

}
}
}
#endif