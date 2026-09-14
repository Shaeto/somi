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